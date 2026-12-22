// SPDX-License-Identifier: Apache-2.0
// ShireOS for the ShireNode (SE-N1) solar water-quality station.
//
// Each wake-up: read the ShireSense probes, run the ShireAlert rules, queue the
// reading, and switch the ShireLink modem on only when there is something to
// send (an alert, or an upload every few samples). Then deep sleep.
#include <Arduino.h>
#include <esp_sleep.h>
#include <esp_system.h>

#include <shirecore.h>

#include "board.h"
#include "hal_modem.h"
#include "hal_sensors.h"
#include "hal_storage.h"

#if __has_include("node_settings.h")
#include "node_settings.h"
#else
#include "node_settings.example.h"
#endif

using namespace shire;

namespace {

constexpr uint32_t kRtcMagic = 0x53454f53;  // "SEOS"
constexpr uint8_t kProbeSamples = 7;
constexpr uint32_t kProbeWarmupMs = 3000;
constexpr uint32_t kNetworkTimeoutMs = 90000;
constexpr size_t kMaxEvents = 8;
constexpr size_t kUploadBatch = 16;
constexpr size_t kRowLen = 320;
constexpr uint32_t kSerialWindowMs = 10000;

// Kept in RTC memory across deep sleep. Plain data only.
struct RtcState {
  uint32_t magic;
  uint32_t clock_s;        // monotonic seconds since first boot
  int64_t unix_offset_s;   // unix time = clock_s + offset, once known
  uint8_t time_known;
  uint32_t seq;
  uint16_t samples_since_upload;
  EngineState engine;
  float last_values[METRIC_COUNT];
  int16_t last_rssi;
  float last_raw[5];       // do_mv, ph_mv, temp_c, distance_cm, batt_v
};

RTC_DATA_ATTR RtcState rtc;

NodeConfig cfg;
char json_rows[kUploadBatch][kRowLen];

uint32_t now_s() { return rtc.clock_s + millis() / 1000; }

Reading last_reading() {
  Reading r;
  r.seq = rtc.seq;
  for (uint8_t m = 0; m < METRIC_COUNT; ++m) r.values[m] = rtc.last_values[m];
  r.rssi = rtc.last_rssi;
  return r;
}

RawReading last_raw() {
  RawReading raw;
  raw.do_mv = rtc.last_raw[0];
  raw.ph_mv = rtc.last_raw[1];
  raw.temp_c = rtc.last_raw[2];
  raw.distance_cm = rtc.last_raw[3];
  raw.batt_v = rtc.last_raw[4];
  return raw;
}

void remember(const Reading& r, const RawReading& raw) {
  for (uint8_t m = 0; m < METRIC_COUNT; ++m) rtc.last_values[m] = r.values[m];
  rtc.last_raw[0] = raw.do_mv;
  rtc.last_raw[1] = raw.ph_mv;
  rtc.last_raw[2] = raw.temp_c;
  rtc.last_raw[3] = raw.distance_cm;
  rtc.last_raw[4] = raw.batt_v;
}

void cold_start() {
  memset(&rtc, 0, sizeof(rtc));
  rtc.magic = kRtcMagic;
  engine_reset(rtc.engine);
  for (uint8_t m = 0; m < METRIC_COUNT; ++m) rtc.last_values[m] = NAN;
  for (float& v : rtc.last_raw) v = NAN;
}

void load_or_provision() {
  if (hal::config_load(cfg)) return;
  config_defaults(cfg);
  copy_str(cfg.device_id, sizeof(cfg.device_id), NODE_DEVICE_ID);
  copy_str(cfg.site_name, sizeof(cfg.site_name), NODE_SITE_NAME);
  cfg.altitude_m = NODE_ALTITUDE_M;
  cfg.sensors = NODE_SENSORS;
  copy_str(cfg.apn, sizeof(cfg.apn), NODE_APN);
  copy_str(cfg.server_host, sizeof(cfg.server_host), NODE_SERVER_HOST);
  cfg.server_port = NODE_SERVER_PORT;
  copy_str(cfg.server_path, sizeof(cfg.server_path), NODE_SERVER_PATH);
  copy_str(cfg.device_token, sizeof(cfg.device_token), NODE_DEVICE_TOKEN);
  add_contact(cfg, NODE_ADMIN_PHONE, LANG_EN, ROLE_ADMIN);
  if (NODE_FARMER_PHONE[0]) add_contact(cfg, NODE_FARMER_PHONE, NODE_FARMER_LANG, ROLE_FARMER);
  hal::config_save(cfg);
  Serial.println(F("[shireos] first boot: settings written to flash"));
}

const char* first_admin() {
  for (const Contact& c : cfg.contacts)
    if (c.phone[0] && c.role == ROLE_ADMIN) return c.phone;
  return "";
}

// After a power-on reset a technician can type the SMS commands on the USB
// serial console (as the first admin) for a few seconds.
void serial_console() {
  Serial.printf("[shireos] %s %s on %s. Type a command (HELP) within %lu s.\n", cfg.device_id,
                kFirmwareVersion, SHIRE_BOARD_NAME, static_cast<unsigned long>(kSerialWindowMs / 1000));
  uint32_t deadline = millis() + kSerialWindowMs;
  char reply[kSmsMax + 40];
  while (static_cast<int32_t>(deadline - millis()) > 0) {
    if (!Serial.available()) {
      delay(20);
      continue;
    }
    String line = Serial.readStringUntil('\n');
    line.trim();
    if (!line.length()) continue;
    const CommandResult res = apply_command(cfg, rtc.engine, first_admin(), line.c_str(), now_s(),
                                            last_reading(), last_raw(), reply, sizeof(reply));
    Serial.println(reply);
    if (res.config_changed) hal::config_save(cfg);
    deadline = millis() + kSerialWindowMs;  // stay open while someone is typing
  }
}

void send_events(const AlertEvent* events, size_t n) {
  char sms[kSmsMax + 40];
  for (size_t i = 0; i < n; ++i) {
    for (const Contact& c : cfg.contacts) {
      if (!c.phone[0]) continue;
      format_event(sms, sizeof(sms), events[i], cfg.site_name, static_cast<Lang>(c.lang));
      const bool ok = hal::modem_send_sms(c.phone, sms);
      Serial.printf("[shirealert] %s -> %s: %s\n", ok ? "sent" : "FAILED", c.phone, sms);
    }
  }
}

void handle_incoming_sms() {
  hal::SmsMessage inbox[4];
  const size_t n = hal::modem_read_sms(inbox, 4);
  char reply[kSmsMax + 40];
  for (size_t i = 0; i < n; ++i) {
    const CommandResult res = apply_command(cfg, rtc.engine, inbox[i].sender, inbox[i].text, now_s(),
                                            last_reading(), last_raw(), reply, sizeof(reply));
    if (!res.handled) continue;  // not on the contact list
    if (res.config_changed) hal::config_save(cfg);
    if (reply[0]) hal::modem_send_sms(inbox[i].sender, reply);
  }
}

bool upload_queue() {
  if (!hal::modem_data(cfg.apn)) return false;
  static char body[kUploadBatch * kRowLen + 128];
  while (hal::queue_count() > 0) {
    const size_t n = hal::queue_peek(&json_rows[0][0], kRowLen, kUploadBatch);
    if (n == 0) return hal::queue_drop(hal::queue_count());  // only corrupt lines left
    const char* rows[kUploadBatch];
    for (size_t i = 0; i < n; ++i) rows[i] = json_rows[i];
    const size_t len = encode_batch(body, sizeof(body), cfg.device_id, rows, n);
    if (len == 0) return false;
    const int status = hal::modem_http_post(NODE_SERVER_HTTPS, cfg.server_host, cfg.server_port,
                                            cfg.server_path, cfg.device_token, body, len);
    Serial.printf("[shireview] upload of %u readings: HTTP %d\n", static_cast<unsigned>(n), status);
    if (status < 200 || status >= 300) return false;
    hal::queue_drop(n);
  }
  return true;
}

void sleep_until_next_sample() {
  bool alarm = false;
  // Sample fast while an alert is active or a breach is waiting for its confirming reading.
  for (const AlertState& a : rtc.engine.alerts) alarm = alarm || a.active || a.streak > 0;
  const uint32_t minutes = alarm ? cfg.alarm_sample_minutes : cfg.sample_minutes;
  const uint32_t sleep_s = (minutes ? minutes : 15) * 60u;
  rtc.clock_s = now_s() + sleep_s;
  Serial.printf("[shireos] sleeping %lu s\n", static_cast<unsigned long>(sleep_s));
  Serial.flush();
  esp_sleep_enable_timer_wakeup(static_cast<uint64_t>(sleep_s) * 1000000ULL);
  esp_deep_sleep_start();
}

}  // namespace

void setup() {
  Serial.begin(115200);
  const bool woke_from_sleep = esp_reset_reason() == ESP_RST_DEEPSLEEP && rtc.magic == kRtcMagic;
  if (!woke_from_sleep) cold_start();

  hal::storage_begin();
  load_or_provision();
  hal::sensors_begin();
  if (!woke_from_sleep) serial_console();

  // 1. Measure.
  const RawReading raw = hal::read_probes(cfg, kProbeSamples, kProbeWarmupMs);
  Reading reading = compute_reading(cfg, raw);
  reading.seq = ++rtc.seq;
  if (rtc.time_known) reading.ts = static_cast<uint32_t>(static_cast<int64_t>(now_s()) + rtc.unix_offset_s);
  reading.rssi = rtc.last_rssi;
  remember(reading, raw);

  // 2. ShireAlert rules.
  AlertEvent events[kMaxEvents];
  const size_t n_events = evaluate(rtc.engine, cfg.limits, reading, now_s(), events, kMaxEvents);

  // 3. Queue the reading for ShireView.
  char line[kRowLen];
  if (encode_reading(line, sizeof(line), cfg.device_id, reading, rtc.engine)) hal::queue_push(line);
  ++rtc.samples_since_upload;

  // 4. Use the modem only when needed: it draws far more power than the rest.
  const bool upload_due = rtc.samples_since_upload >= cfg.upload_every;
  if (n_events > 0 || upload_due) {
    if (hal::modem_begin(kNetworkTimeoutMs)) {
      rtc.last_rssi = hal::modem_rssi_dbm();
      const uint32_t unix_now = hal::modem_unix_time();
      if (unix_now) {
        rtc.unix_offset_s = static_cast<int64_t>(unix_now) - static_cast<int64_t>(now_s());
        rtc.time_known = 1;
      }
      send_events(events, n_events);
      handle_incoming_sms();
      if (upload_due && !upload_queue()) Serial.println(F("[shireview] upload failed; data stays queued"));
    } else {
      Serial.println(F("[shirelink] no network; alerts and data wait for the next wake-up"));
      // Make raised alerts due again at the next wake-up so the SMS is not lost.
      const uint32_t t = now_s();
      for (uint8_t i = 0; i < ALERT_COUNT; ++i) {
        AlertState& a = rtc.engine.alerts[i];
        const uint32_t repeat_s = static_cast<uint32_t>(kRules[i].repeat_minutes) * 60u;
        if (a.active) a.last_sent_s = t > repeat_s ? t - repeat_s : 0;
      }
    }
    if (upload_due) rtc.samples_since_upload = 0;  // retry with the next batch, not every wake-up
    hal::modem_power_off();
  }

  sleep_until_next_sample();
}

void loop() {}
