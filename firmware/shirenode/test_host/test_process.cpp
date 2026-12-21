// SPDX-License-Identifier: Apache-2.0
#include "calibration.h"
#include "config.h"
#include "process.h"
#include "shiretest.h"

using namespace shire;

namespace {

NodeConfig calibrated() {
  NodeConfig cfg;
  config_defaults(cfg);
  cfg.altitude_m = 0.0f;
  cfg.do_cal.sat_mv = 1600.0f;
  cfg.do_cal.sat_temp_c = 25.0f;
  cfg.ph_cal.mv7 = 1500.0f;
  cfg.ph_cal.mv4 = 2030.0f;
  cfg.sensors |= SENSOR_LEVEL;
  cfg.level_mount_cm = 150.0f;
  return cfg;
}

}  // namespace

SHIRE_TEST(compute_reading_applies_calibrations) {
  const NodeConfig cfg = calibrated();
  RawReading raw;
  raw.do_mv = 1600.0f;
  raw.temp_c = 25.0f;
  raw.ph_mv = 1500.0f;
  raw.distance_cm = 40.0f;
  raw.batt_v = 4.01f;
  const Reading r = compute_reading(cfg, raw);
  CHECK_NEAR(r.get(METRIC_DO), do_saturation_mgl(25.0f, 101.325f), 1e-3);
  CHECK_NEAR(r.get(METRIC_PH), 7.0, 1e-4);
  CHECK_NEAR(r.get(METRIC_LEVEL), 110.0, 1e-4);
  CHECK_NEAR(r.get(METRIC_BATT), 4.01, 1e-4);
}

SHIRE_TEST(unfitted_probes_stay_missing) {
  NodeConfig cfg = calibrated();
  cfg.sensors = SENSOR_TEMP;
  RawReading raw;
  raw.temp_c = 26.0f;
  raw.do_mv = 1500.0f;
  const Reading r = compute_reading(cfg, raw);
  CHECK(isnan(r.get(METRIC_DO)));
  CHECK(isnan(r.get(METRIC_PH)));
  CHECK_NEAR(r.get(METRIC_TEMP), 26.0, 1e-6);
}

SHIRE_TEST(probe_faults_pass_through) {
  const NodeConfig cfg = calibrated();
  RawReading raw;
  raw.temp_c = kFaultValue;  // DS18B20 unplugged
  raw.do_mv = 1600.0f;
  raw.ph_mv = kFaultValue;
  raw.distance_cm = kFaultValue;
  const Reading r = compute_reading(cfg, raw);
  CHECK(r.get(METRIC_TEMP) == kFaultValue);
  CHECK(isnan(r.get(METRIC_DO)));  // cannot compensate without temperature
  CHECK(r.get(METRIC_PH) == kFaultValue);
  CHECK(r.get(METRIC_LEVEL) == kFaultValue);
}

SHIRE_TEST(network_time_to_unix) {
  // 2027-07-01 08:30:00 in Malawi (UTC+2) = 06:30:00 UTC = 1814423400.
  CHECK(unix_time(27, 7, 1, 8, 30, 0, 2.0f) == 1814423400u);
  CHECK(unix_time(2027, 7, 1, 6, 30, 0, 0.0f) == 1814423400u);
  CHECK(unix_time(2028, 2, 29, 0, 0, 0, 0.0f) == 1835395200u);  // leap day
  CHECK(unix_time(1980, 1, 6, 0, 0, 0, 0.0f) == 0u);  // modem default date
}

SHIRE_TEST(signal_quality) {
  CHECK(csq_to_dbm(0) == -113);
  CHECK(csq_to_dbm(17) == -79);
  CHECK(csq_to_dbm(31) == -51);
  CHECK(csq_to_dbm(99) == 0);
}
