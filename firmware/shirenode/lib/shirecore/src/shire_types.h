// SPDX-License-Identifier: Apache-2.0
// ShireOS core types shared by every ShireNode module.
#pragma once

#include <math.h>
#include <stdint.h>

#include "generated_tables.h"

namespace shire {

constexpr const char* kFirmwareVersion = "0.1.1";

// A value the hardware layer writes when a probe is wired but fails
// (for example a disconnected DS18B20). It is outside every metric range,
// so the alert engine reports it as a sensor fault.
constexpr float kFaultValue = -999.0f;

inline bool is_number(float v) { return !isnan(v) && !isinf(v); }

// One processed sample. NAN means "not measured" (probe not fitted).
struct Reading {
  uint32_t seq = 0;
  uint32_t ts = 0;  // Unix time in seconds; 0 when network time is unknown
  float values[METRIC_COUNT] = {NAN, NAN, NAN, NAN, NAN};
  int16_t rssi = 0;  // modem signal in dBm; 0 when unknown

  float get(Metric m) const { return values[m]; }
  void set(Metric m, float v) { values[m] = v; }
};

// Raw probe outputs, kept so SMS calibration commands can use them.
struct RawReading {
  float do_mv = NAN;
  float ph_mv = NAN;
  float temp_c = NAN;
  float distance_cm = NAN;
  float batt_v = NAN;
};

// True when a measured value lies inside the physical range of its metric.
inline bool in_range(Metric m, float v) {
  return is_number(v) && v >= kMetrics[m].min && v <= kMetrics[m].max;
}

}  // namespace shire
