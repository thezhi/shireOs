// SPDX-License-Identifier: Apache-2.0
#include "process.h"

#include "calibration.h"

namespace shire {

namespace {

bool fitted(const NodeConfig& cfg, uint8_t bit) { return (cfg.sensors & bit) != 0; }

bool is_fault(float v) { return v == kFaultValue; }

// Days since 1970-01-01 for a civil date (Howard Hinnant's algorithm).
int32_t days_from_civil(int32_t y, uint32_t m, uint32_t d) {
  y -= m <= 2;
  const int32_t era = (y >= 0 ? y : y - 399) / 400;
  const uint32_t yoe = static_cast<uint32_t>(y - era * 400);
  const uint32_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const uint32_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + static_cast<int32_t>(doe) - 719468;
}

}  // namespace

Reading compute_reading(const NodeConfig& cfg, const RawReading& raw) {
  Reading r;
  const float temp = raw.temp_c;
  const bool temp_ok = fitted(cfg, SENSOR_TEMP) && in_range(METRIC_TEMP, temp);

  if (fitted(cfg, SENSOR_TEMP)) r.set(METRIC_TEMP, temp);

  if (fitted(cfg, SENSOR_DO)) {
    if (is_fault(raw.do_mv)) {
      r.set(METRIC_DO, kFaultValue);
    } else if (temp_ok) {
      const float p = pressure_kpa_from_altitude(cfg.altitude_m);
      r.set(METRIC_DO, do_from_mv(raw.do_mv, temp, p, cfg.do_cal));
    }
  }

  if (fitted(cfg, SENSOR_PH)) {
    if (is_fault(raw.ph_mv)) r.set(METRIC_PH, kFaultValue);
    else r.set(METRIC_PH, ph_from_mv(raw.ph_mv, temp_ok ? temp : NAN, cfg.ph_cal));
  }

  if (fitted(cfg, SENSOR_LEVEL)) {
    if (is_fault(raw.distance_cm)) r.set(METRIC_LEVEL, kFaultValue);
    else r.set(METRIC_LEVEL, level_from_distance(cfg.level_mount_cm, raw.distance_cm));
  }

  if (fitted(cfg, SENSOR_BATT)) r.set(METRIC_BATT, raw.batt_v);
  return r;
}

uint32_t unix_time(int year, int month, int day, int hour, int minute, int second, float tz_hours) {
  if (year < 100) year += 2000;  // modems report two-digit years
  if (year < 2020 || month < 1 || month > 12 || day < 1 || day > 31) return 0;
  const int64_t days = days_from_civil(year, static_cast<uint32_t>(month), static_cast<uint32_t>(day));
  int64_t t = days * 86400LL + hour * 3600LL + minute * 60LL + second;
  t -= static_cast<int64_t>(tz_hours * 3600.0f);
  return t > 0 ? static_cast<uint32_t>(t) : 0;
}

int16_t csq_to_dbm(int csq) {
  if (csq < 0 || csq > 31) return 0;
  return static_cast<int16_t>(-113 + 2 * csq);
}

}  // namespace shire
