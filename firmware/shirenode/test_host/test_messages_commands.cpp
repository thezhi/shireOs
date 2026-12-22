// SPDX-License-Identifier: Apache-2.0
#include <string.h>

#include "commands.h"
#include "config.h"
#include "messages.h"
#include "payload.h"
#include "shiretest.h"

using namespace shire;

namespace {

NodeConfig make_config() {
  NodeConfig cfg;
  config_defaults(cfg);
  copy_str(cfg.device_id, sizeof(cfg.device_id), "SE-N1-0007");
  copy_str(cfg.site_name, sizeof(cfg.site_name), "Nsanje Cluster 2");
  add_contact(cfg, "+265888000111", LANG_EN, ROLE_ADMIN);
  add_contact(cfg, "0999123456", LANG_NY, ROLE_FARMER);
  return cfg;
}

}  // namespace

SHIRE_TEST(alert_sms_in_english_and_chichewa) {
  AlertEvent e{EVT_RAISED, ALERT_DO_CRIT, METRIC_DO, 2.53f, SEV_CRITICAL};
  char sms[200];
  format_event(sms, sizeof(sms), e, "Mwanza Pond 3", LANG_EN);
  CHECK_STR(sms, "ShireAlert Mwanza Pond 3: oxygen very low (2.5 mg/L). Stop feeding, aerate or add fresh water. After dark wait for first light.");
  format_event(sms, sizeof(sms), e, "Mwanza Pond 3", LANG_NY);
  CHECK_CONTAINS(sms, "mpweya m'madzi watsika kwambiri (2.5 mg/L)");
}

SHIRE_TEST(cleared_message_tidies_empty_unit) {
  AlertEvent e{EVT_CLEARED, ALERT_PH_HIGH, METRIC_PH, 7.24f, SEV_WARNING};
  char sms[200];
  format_event(sms, sizeof(sms), e, "Lakeside Cage 1", LANG_EN);
  CHECK_STR(sms, "ShireAlert Lakeside Cage 1: pH back to normal (7.2).");
}

SHIRE_TEST(fault_message_names_the_probe) {
  AlertEvent e{EVT_FAULT, ALERT_NONE, METRIC_TEMP, kFaultValue, SEV_WARNING};
  char sms[200];
  format_event(sms, sizeof(sms), e, "Site", LANG_EN);
  CHECK_STR(sms, "ShireAlert Site: Temperature sensor fault. Call ShireCare to check the station.");
}

SHIRE_TEST(every_message_fits_one_sms) {
  const char* site = "ABCDEFGHIJKLMNOPQRST";  // 20 characters, the maximum
  char sms[400];
  for (uint8_t lang = 0; lang < LANG_COUNT; ++lang) {
    for (uint8_t id = 0; id < MSG_COUNT; ++id) {
      const Metric metric = id < ALERT_COUNT ? kRules[id].metric : METRIC_LEVEL;
      const size_t len = fill_template(sms, sizeof(sms), kMessages[lang][id], site, metric, 999.99f,
                                       static_cast<Lang>(lang));
      CHECK(len <= kSmsMax);
    }
  }
}

SHIRE_TEST(status_reply) {
  EngineState st;
  engine_reset(st);
  st.alerts[ALERT_DO_LOW].active = 1;
  Reading r;
  r.set(METRIC_DO, 3.84f);
  r.set(METRIC_TEMP, 28.04f);
  r.set(METRIC_PH, 7.31f);
  r.set(METRIC_BATT, 3.987f);
  char sms[200];
  format_status(sms, sizeof(sms), "Pond 3", r, st);
  CHECK_STR(sms, "ShireNode Pond 3: O2 3.8 mg/L, 28.0 C, pH 7.3, level -- cm, batt 3.99 V. Alerts: DO_LOW.");
  CHECK(strlen(sms) <= kSmsMax);
}

SHIRE_TEST(limits_reply) {
  Limits l;
  limits_defaults(l);
  char sms[200];
  format_limits(sms, sizeof(sms), l);
  CHECK_CONTAINS(sms, "DO_CRIT 3 DO_LOW 4 ");
  CHECK_CONTAINS(sms, "LEVEL_LOW off");
  CHECK(strlen(sms) <= kSmsMax);
}

SHIRE_TEST(phone_numbers_normalise_to_e164) {
  char out[kPhoneLen];
  CHECK(normalize_phone("0999 123 456", out, sizeof(out)));
  CHECK_STR(out, "+265999123456");
  CHECK(normalize_phone("265888000111", out, sizeof(out)));
  CHECK_STR(out, "+265888000111");
  CHECK(normalize_phone("+265-888-000-111", out, sizeof(out)));
  CHECK_STR(out, "+265888000111");
  CHECK(normalize_phone("00447700900123", out, sizeof(out)));
  CHECK_STR(out, "+447700900123");
  CHECK(normalize_phone("999123456", out, sizeof(out)));
  CHECK_STR(out, "+265999123456");
  CHECK(!normalize_phone("hello", out, sizeof(out)));
  CHECK(!normalize_phone("123", out, sizeof(out)));
}

SHIRE_TEST(parse_commands) {
  Command c;
  CHECK(parse_command("  status ", c) && c.type == CMD_STATUS);
  CHECK(parse_command("set do_crit 2.8", c) && c.type == CMD_SET && c.code == ALERT_DO_CRIT);
  CHECK_NEAR(c.value, 2.8, 1e-6);
  CHECK(parse_command("SET LEVEL_HIGH OFF", c) && c.type == CMD_SET && isnan(c.value));
  CHECK(!parse_command("SET DO_CRIT 40", c));  // outside the oxygen range
  CHECK(!parse_command("SET NOPE 3", c));
  CHECK(parse_command("pause 6", c) && c.type == CMD_PAUSE && c.number == 6);
  CHECK(!parse_command("PAUSE 100", c));
  CHECK(parse_command("INTERVAL 10", c) && c.number == 10);
  CHECK(!parse_command("INTERVAL 1", c));
  CHECK(parse_command("lang chichewa", c) && c.lang == LANG_NY);
  CHECK(parse_command("ADD 0881234567 NY ADMIN", c) && c.type == CMD_ADD && c.role == ROLE_ADMIN && c.lang == LANG_NY);
  CHECK_STR(c.phone, "+265881234567");
  CHECK(parse_command("CAL LEVEL 120", c) && c.cal == CAL_LEVEL);
  CHECK(parse_command("cal ph7", c) && c.cal == CAL_PH7);
  CHECK(!parse_command("CAL PH9", c));
  CHECK(!parse_command("STATUS NOW PLEASE", c));
  CHECK(!parse_command("", c));
}

SHIRE_TEST(roles_limit_commands) {
  CHECK(command_allowed(CMD_STATUS, ROLE_FARMER));
  CHECK(command_allowed(CMD_PAUSE, ROLE_FARMER));
  CHECK(!command_allowed(CMD_SET, ROLE_FARMER));
  CHECK(!command_allowed(CMD_CAL, ROLE_FARMER));
  CHECK(command_allowed(CMD_CAL, ROLE_ADMIN));
  CHECK(!command_allowed(CMD_STATUS, ROLE_NONE));
}

SHIRE_TEST(apply_commands_from_contacts) {
  NodeConfig cfg = make_config();
  EngineState st;
  engine_reset(st);
  Reading last;
  RawReading raw;
  raw.do_mv = 1612.0f;
  raw.temp_c = 26.5f;
  raw.distance_cm = 40.0f;
  char reply[200];

  CommandResult r = apply_command(cfg, st, "+15550001111", "STATUS", 0, last, raw, reply, sizeof(reply));
  CHECK(!r.handled);  // strangers are ignored

  r = apply_command(cfg, st, "0999123456", "SET DO_CRIT 2.5", 0, last, raw, reply, sizeof(reply));
  CHECK(r.handled && !r.config_changed);
  CHECK_CONTAINS(reply, "technician");

  r = apply_command(cfg, st, "0999123456", "PAUSE 2", 100, last, raw, reply, sizeof(reply));
  CHECK(st.muted_until_s == 100 + 7200);

  r = apply_command(cfg, st, "+265888000111", "SET DO_CRIT 2.5", 0, last, raw, reply, sizeof(reply));
  CHECK(r.config_changed);
  CHECK_NEAR(cfg.limits.threshold[ALERT_DO_CRIT], 2.5, 1e-6);

  r = apply_command(cfg, st, "+265888000111", "CAL DO", 0, last, raw, reply, sizeof(reply));
  CHECK(r.config_changed);
  CHECK_NEAR(cfg.do_cal.sat_mv, 1612.0, 1e-3);
  CHECK_NEAR(cfg.do_cal.sat_temp_c, 26.5, 1e-3);

  r = apply_command(cfg, st, "+265888000111", "CAL LEVEL 110", 0, last, raw, reply, sizeof(reply));
  CHECK_NEAR(cfg.level_mount_cm, 150.0, 1e-3);
  CHECK(cfg.sensors & SENSOR_LEVEL);

  r = apply_command(cfg, st, "0999123456", "LANG EN", 0, last, raw, reply, sizeof(reply));
  CHECK(cfg.contacts[find_contact(cfg, "0999123456")].lang == LANG_EN);

  r = apply_command(cfg, st, "+265888000111", "REMOVE +265888000111", 0, last, raw, reply, sizeof(reply));
  CHECK_CONTAINS(reply, "last admin");
  CHECK(role_of(cfg, "+265888000111") == ROLE_ADMIN);

  r = apply_command(cfg, st, "+265888000111", "blah", 0, last, raw, reply, sizeof(reply));
  CHECK(r.handled);
  CHECK_CONTAINS(reply, "HELP");
}

SHIRE_TEST(contact_list_limits) {
  NodeConfig cfg = make_config();
  char phone[20];
  size_t added = 0;
  for (int i = 0; i < 10; ++i) {
    snprintf(phone, sizeof(phone), "09991000%02d", i);
    if (add_contact(cfg, phone, LANG_EN, ROLE_FARMER)) ++added;
  }
  CHECK(added == kMaxContacts - 2);
  CHECK(admin_count(cfg) == 1);
}

SHIRE_TEST(config_crc_detects_changes) {
  NodeConfig cfg = make_config();
  config_seal(cfg);
  CHECK(config_valid(cfg));
  cfg.sample_minutes = 7;
  CHECK(!config_valid(cfg));
  config_seal(cfg);
  CHECK(config_valid(cfg));
  cfg.layout = kConfigLayout + 1;
  CHECK(!config_valid(cfg));
}

SHIRE_TEST(reading_json) {
  EngineState st;
  engine_reset(st);
  st.alerts[ALERT_DO_LOW].active = 1;
  Reading r;
  r.seq = 42;
  r.ts = 1798761600;
  r.set(METRIC_DO, 3.84f);
  r.set(METRIC_TEMP, 28.04f);
  r.rssi = -79;
  char json[400];
  const size_t len = encode_reading(json, sizeof(json), "SE-N1-0007", r, st);
  CHECK(len > 0);
  CHECK_STR(json,
            "{\"seq\":42,\"ts\":1798761600,\"do_mgl\":3.84,\"temp_c\":28.04,\"ph\":null,\"level_cm\":null,"
            "\"batt_v\":null,\"rssi\":-79,\"alerts\":[\"DO_LOW\"],\"faults\":0}");
  char small[20];
  CHECK(encode_reading(small, sizeof(small), "SE-N1-0007", r, st) == 0);
  CHECK(encode_reading(json, sizeof(json), "bad id\"", r, st) == 0);
}

SHIRE_TEST(batch_json) {
  const char* objs[] = {"{\"seq\":1}", "{\"seq\":2}"};
  char json[200];
  CHECK(encode_batch(json, sizeof(json), "SE-N1-0007", objs, 2) > 0);
  CHECK_STR(json, "{\"v\":1,\"device\":\"SE-N1-0007\",\"fw\":\"0.1.1\",\"readings\":[{\"seq\":1},{\"seq\":2}]}");
}
