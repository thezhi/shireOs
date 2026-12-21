// SPDX-License-Identifier: Apache-2.0
#include "rules.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

namespace shire {

namespace {

enum Transition : uint8_t { T_NONE = 0, T_RAISED, T_CLEARED, T_HELD };

// superseded_by[i] = the rule that mutes rule i while active.
void superseded_by(AlertCode* out) {
  for (uint8_t i = 0; i < ALERT_COUNT; ++i) out[i] = ALERT_NONE;
  for (uint8_t j = 0; j < ALERT_COUNT; ++j) {
    const AlertCode s = kRules[j].supersedes;
    if (s != ALERT_NONE && s < ALERT_COUNT) out[s] = kRules[j].code;
  }
}

bool breaches(const RuleDef& rule, float threshold, float v) {
  return rule.op == OP_LT ? v < threshold : v > threshold;
}

bool recovered(const RuleDef& rule, float threshold, float v) {
  return rule.op == OP_LT ? v >= threshold + rule.hysteresis : v <= threshold - rule.hysteresis;
}

void push(AlertEvent* out, size_t max_out, size_t& n, EventType type, AlertCode code, Metric metric,
          float value, Severity severity) {
  if (n >= max_out) return;
  out[n].type = type;
  out[n].code = code;
  out[n].metric = metric;
  out[n].value = value;
  out[n].severity = severity;
  ++n;
}

}  // namespace

void limits_defaults(Limits& limits) {
  for (uint8_t i = 0; i < ALERT_COUNT; ++i) limits.threshold[i] = kRules[i].threshold;
}

void engine_reset(EngineState& state) { memset(&state, 0, sizeof(state)); }

bool is_active(const EngineState& state, AlertCode code) {
  return code < ALERT_COUNT && state.alerts[code].active;
}

size_t evaluate(EngineState& state, const Limits& limits, const Reading& reading, uint32_t now_s,
                AlertEvent* out, size_t max_out) {
  size_t n = 0;
  const bool muted = now_s < state.muted_until_s;

  // Sensor faults: a value is present but physically impossible.
  bool faulted[METRIC_COUNT] = {false, false, false, false, false};
  for (uint8_t m = 0; m < METRIC_COUNT; ++m) {
    const float v = reading.values[m];
    if (isnan(v)) continue;  // not measured
    const uint8_t bit = static_cast<uint8_t>(1u << m);
    if (!in_range(static_cast<Metric>(m), v)) {
      faulted[m] = true;
      if (!(state.fault_mask & bit)) {
        state.fault_mask |= bit;
        if (!muted) push(out, max_out, n, EVT_FAULT, ALERT_NONE, static_cast<Metric>(m), v, SEV_WARNING);
      }
    } else {
      state.fault_mask &= static_cast<uint8_t>(~bit);
    }
  }

  // Pass 1: update every rule's state.
  Transition tr[ALERT_COUNT];
  for (uint8_t i = 0; i < ALERT_COUNT; ++i) {
    tr[i] = T_NONE;
    const RuleDef& rule = kRules[i];
    AlertState& st = state.alerts[i];
    const float threshold = limits.threshold[i];
    const float v = reading.values[rule.metric];
    if (isnan(threshold)) {  // rule switched off for this site
      st.active = 0;
      st.streak = 0;
      continue;
    }
    if (isnan(v) || faulted[rule.metric]) continue;  // keep state as it is
    if (!st.active) {
      if (breaches(rule, threshold, v)) {
        if (st.streak < 255) ++st.streak;
        if (st.streak >= rule.confirm) {
          st.active = 1;
          st.raised_s = now_s;
          tr[i] = T_RAISED;
        }
      } else {
        st.streak = 0;
      }
    } else if (recovered(rule, threshold, v)) {
      st.active = 0;
      st.streak = 0;
      tr[i] = T_CLEARED;
    } else {
      tr[i] = T_HELD;
    }
  }

  // Pass 2: decide which messages to send.
  AlertCode muted_by[ALERT_COUNT];
  superseded_by(muted_by);
  for (uint8_t i = 0; i < ALERT_COUNT; ++i) {
    if (tr[i] == T_NONE) continue;
    const RuleDef& rule = kRules[i];
    AlertState& st = state.alerts[i];
    const float v = reading.values[rule.metric];
    const AlertCode boss = muted_by[i];
    const bool suppressed = boss != ALERT_NONE && state.alerts[boss].active;
    // PAUSE silences warnings only: critical alerts always go out.
    const bool quiet = muted && rule.severity != SEV_CRITICAL;

    if (tr[i] == T_RAISED) {
      st.last_sent_s = now_s;  // covered by this SMS, or by the boss alert's SMS
      if (!suppressed && !quiet) push(out, max_out, n, EVT_RAISED, rule.code, rule.metric, v, rule.severity);
    } else if (tr[i] == T_CLEARED) {
      const bool boss_cleared_now = boss != ALERT_NONE && tr[boss] == T_CLEARED;
      if (suppressed || boss_cleared_now) continue;  // the boss alert's message covers it
      const AlertCode lower = rule.supersedes;
      if (lower != ALERT_NONE && state.alerts[lower].active) {
        // Downgrade, e.g. oxygen no longer critical but still low.
        state.alerts[lower].last_sent_s = now_s;
        if (!(muted && kRules[lower].severity != SEV_CRITICAL))
          push(out, max_out, n, EVT_RAISED, lower, kRules[lower].metric, v, kRules[lower].severity);
      } else if (!quiet) {
        push(out, max_out, n, EVT_CLEARED, rule.code, rule.metric, v, rule.severity);
      }
    } else {  // T_HELD
      if (suppressed) continue;
      const uint32_t repeat_s = static_cast<uint32_t>(rule.repeat_minutes) * 60u;
      if (repeat_s > 0 && now_s - st.last_sent_s >= repeat_s) {
        if (!quiet) {
          st.last_sent_s = now_s;
          push(out, max_out, n, EVT_REPEAT, rule.code, rule.metric, v, rule.severity);
        }
      }
    }
  }
  return n;
}

size_t active_codes(const EngineState& state, char* out, size_t n) {
  if (n == 0) return 0;
  out[0] = '\0';
  size_t len = 0;
  for (uint8_t i = 0; i < ALERT_COUNT; ++i) {
    if (!state.alerts[i].active) continue;
    const int w = snprintf(out + len, n - len, "%s%s", len ? "," : "", kRules[i].name);
    if (w < 0 || static_cast<size_t>(w) >= n - len) break;
    len += static_cast<size_t>(w);
  }
  return len;
}

AlertCode code_from_name(const char* name) {
  if (!name) return ALERT_NONE;
  for (uint8_t i = 0; i < ALERT_COUNT; ++i) {
    const char* a = kRules[i].name;
    const char* b = name;
    while (*a && *b && toupper(static_cast<unsigned char>(*a)) == toupper(static_cast<unsigned char>(*b))) {
      ++a;
      ++b;
    }
    if (*a == '\0' && *b == '\0') return kRules[i].code;
  }
  return ALERT_NONE;
}

}  // namespace shire
