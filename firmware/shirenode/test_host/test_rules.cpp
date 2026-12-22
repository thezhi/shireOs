// SPDX-License-Identifier: Apache-2.0
#include "rules.h"
#include "shiretest.h"

using namespace shire;

namespace {

struct Bench {
  EngineState state;
  Limits limits;
  AlertEvent events[16];
  uint32_t now = 0;
  Bench() {
    engine_reset(state);
    limits_defaults(limits);
  }
  size_t feed(float do_mgl, float temp_c = 27.0f, float ph = 7.5f) {
    Reading r;
    r.set(METRIC_DO, do_mgl);
    r.set(METRIC_TEMP, temp_c);
    r.set(METRIC_PH, ph);
    r.set(METRIC_BATT, 4.0f);
    return evaluate(state, limits, r, now, events, 16);
  }
};

}  // namespace

SHIRE_TEST(normal_water_raises_nothing) {
  Bench b;
  CHECK(b.feed(6.5f) == 0);
  CHECK(!is_active(b.state, ALERT_DO_LOW));
}

SHIRE_TEST(critical_oxygen_needs_two_readings) {
  Bench b;
  CHECK(b.feed(2.5f) == 0);  // one low reading could be a probe glitch
  b.now += 300;
  const size_t n = b.feed(2.5f);
  CHECK(n == 1);
  CHECK(b.events[0].type == EVT_RAISED);
  CHECK(b.events[0].code == ALERT_DO_CRIT);
  CHECK(b.events[0].severity == SEV_CRITICAL);
  CHECK_NEAR(b.events[0].value, 2.5, 1e-6);
}

SHIRE_TEST(low_oxygen_needs_two_readings) {
  Bench b;
  CHECK(b.feed(3.8f) == 0);
  b.now += 900;
  CHECK(b.feed(3.7f) == 1);
  CHECK(b.events[0].code == ALERT_DO_LOW);
}

SHIRE_TEST(one_dip_resets_the_streak) {
  Bench b;
  b.feed(3.8f);
  b.feed(5.0f);
  CHECK(b.feed(3.8f) == 0);
}

SHIRE_TEST(critical_mutes_low_and_repeats_every_30_minutes) {
  Bench b;
  b.feed(2.5f);
  b.now += 300;
  CHECK(b.feed(2.4f) == 1);  // DO_CRIT raised on the second reading; DO_LOW is muted by it
  CHECK(is_active(b.state, ALERT_DO_LOW));
  b.now = 300 + 1800;
  const size_t n = b.feed(2.3f);
  CHECK(n == 1);
  CHECK(b.events[0].type == EVT_REPEAT);
  CHECK(b.events[0].code == ALERT_DO_CRIT);
}

SHIRE_TEST(recovery_from_critical_downgrades_to_low) {
  Bench b;
  b.feed(2.5f);
  b.now += 300;
  b.feed(2.6f);
  b.now += 300;
  const size_t n = b.feed(3.6f);  // above 3.0 + 0.5 hysteresis, still below 4.0
  CHECK(n == 1);
  CHECK(b.events[0].type == EVT_RAISED);
  CHECK(b.events[0].code == ALERT_DO_LOW);
  b.now += 300;
  CHECK(b.feed(4.2f) == 0);  // inside DO_LOW hysteresis band
  b.now += 300;
  const size_t m = b.feed(4.6f);
  CHECK(m == 1);
  CHECK(b.events[0].type == EVT_CLEARED);
  CHECK(b.events[0].code == ALERT_DO_LOW);
}

SHIRE_TEST(jump_back_to_normal_sends_one_message) {
  Bench b;
  b.feed(2.5f);
  b.now += 300;
  b.feed(2.5f);
  b.now += 300;
  const size_t n = b.feed(6.0f);
  CHECK(n == 1);
  CHECK(b.events[0].type == EVT_CLEARED);
  CHECK(b.events[0].code == ALERT_DO_CRIT);
  CHECK(!is_active(b.state, ALERT_DO_LOW));
}

SHIRE_TEST(pause_silences_warnings_but_not_critical) {
  Bench b;
  b.state.muted_until_s = 7200;
  b.feed(3.8f);
  CHECK(b.feed(3.8f) == 0);  // DO_LOW raised silently
  CHECK(is_active(b.state, ALERT_DO_LOW));
  b.now += 300;
  b.feed(2.0f);
  b.now += 300;
  const size_t n = b.feed(2.0f);
  CHECK(n == 1);
  CHECK(b.events[0].code == ALERT_DO_CRIT);
}

SHIRE_TEST(sensor_fault_reported_once) {
  Bench b;
  size_t n = b.feed(6.0f, kFaultValue);
  CHECK(n == 1);
  CHECK(b.events[0].type == EVT_FAULT);
  CHECK(b.events[0].metric == METRIC_TEMP);
  b.now += 900;
  CHECK(b.feed(6.0f, kFaultValue) == 0);
  b.now += 900;
  CHECK(b.feed(6.0f, 27.0f) == 0);
  CHECK((b.state.fault_mask & (1u << METRIC_TEMP)) == 0);
}

SHIRE_TEST(missing_probe_is_not_a_fault) {
  Bench b;
  Reading r;
  r.set(METRIC_DO, 6.0f);
  CHECK(evaluate(b.state, b.limits, r, 0, b.events, 16) == 0);
  CHECK(b.state.fault_mask == 0);
}

SHIRE_TEST(level_rules_off_until_set) {
  Bench b;
  Reading r;
  r.set(METRIC_LEVEL, 5.0f);
  CHECK(evaluate(b.state, b.limits, r, 0, b.events, 16) == 0);
  b.limits.threshold[ALERT_LEVEL_LOW] = 60.0f;
  evaluate(b.state, b.limits, r, 1, b.events, 16);
  evaluate(b.state, b.limits, r, 2, b.events, 16);
  const size_t n = evaluate(b.state, b.limits, r, 3, b.events, 16);
  CHECK(n == 1);
  CHECK(b.events[0].code == ALERT_LEVEL_LOW);
}

SHIRE_TEST(hot_water_and_ph) {
  Bench b;
  b.feed(6.0f, 33.0f, 9.3f);
  b.feed(6.0f, 33.0f, 9.3f);
  const size_t n = b.feed(6.0f, 33.0f, 9.3f);
  CHECK(n == 1);  // TEMP_HIGH came on the second reading, PH_HIGH on this third one
  CHECK(b.events[0].code == ALERT_PH_HIGH);
  CHECK(is_active(b.state, ALERT_TEMP_HIGH));
}

SHIRE_TEST(active_code_list) {
  Bench b;
  b.feed(2.0f);
  b.feed(2.0f);
  char buf[64];
  active_codes(b.state, buf, sizeof(buf));
  CHECK_STR(buf, "DO_CRIT,DO_LOW");
}

SHIRE_TEST(code_lookup_ignores_case) {
  CHECK(code_from_name("do_crit") == ALERT_DO_CRIT);
  CHECK(code_from_name("PH_HIGH") == ALERT_PH_HIGH);
  CHECK(code_from_name("DO") == ALERT_NONE);
  CHECK(code_from_name("DO_CRITX") == ALERT_NONE);
}
