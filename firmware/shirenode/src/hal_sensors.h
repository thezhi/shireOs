// SPDX-License-Identifier: Apache-2.0
// ShireSense probe drivers for the ShireNode (ESP32 only).
#pragma once

#include <stdint.h>

#include <shirecore.h>

namespace hal {

void sensors_begin();

// Switch the probe supply on, wait for the probes to settle, take `samples`
// readings of each fitted probe and return the medians. Probes that are
// fitted but fail report shire::kFaultValue.
shire::RawReading read_probes(const shire::NodeConfig& cfg, uint8_t samples, uint32_t warmup_ms);

}  // namespace hal
