// SPDX-License-Identifier: Apache-2.0
// Turn raw probe outputs into a Reading, plus small helpers for the modem.
#pragma once

#include <stdint.h>

#include "config.h"
#include "shire_types.h"

namespace shire {

// Apply the calibrations in cfg to the raw outputs. Probes not fitted stay
// NAN; fitted probes that report kFaultValue keep it, so the alert engine
// can report a sensor fault.
Reading compute_reading(const NodeConfig& cfg, const RawReading& raw);

// Unix time (UTC) from local calendar time and the network's time-zone offset
// in hours. Returns 0 for dates before 2020 (the modem has no time yet).
uint32_t unix_time(int year, int month, int day, int hour, int minute, int second, float tz_hours);

// Signal strength in dBm from the modem's CSQ value (0..31, 99 unknown).
int16_t csq_to_dbm(int csq);

}  // namespace shire
