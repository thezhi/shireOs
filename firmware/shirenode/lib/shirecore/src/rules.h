// SPDX-License-Identifier: Apache-2.0
// ShireAlert rule engine as it runs on the ShireNode. The same rules run on
// the ShireView server (software/src/shirealert/rules.py); both come from
// software/src/shirealert/spec/alert_rules.json.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "generated_tables.h"
#include "shire_types.h"

namespace shire {

// Site limits. A threshold of NAN switches that rule off.
struct Limits {
  float threshold[ALERT_COUNT];
};
void limits_defaults(Limits& limits);

struct AlertState {
  uint8_t streak;       // consecutive breaching readings
  uint8_t active;       // 1 while the alert is raised
  uint32_t raised_s;    // engine time when raised
  uint32_t last_sent_s; // engine time of the last SMS for this alert
};

// Plain data, so it can live in RTC memory across deep sleep.
struct EngineState {
  AlertState alerts[ALERT_COUNT];
  uint8_t fault_mask;    // bit per Metric: sensor fault reported
  uint32_t muted_until_s;
};
void engine_reset(EngineState& state);

enum EventType : uint8_t {
  EVT_RAISED = 1,
  EVT_REPEAT = 2,
  EVT_CLEARED = 3,
  EVT_FAULT = 4,
};

struct AlertEvent {
  EventType type;
  AlertCode code;  // ALERT_NONE for EVT_FAULT
  Metric metric;
  float value;
  Severity severity;
};

// Evaluate one reading. now_s is a monotonic clock in seconds (it does not
// need to be calendar time). Writes at most max_out events to out and
// returns how many were written. States are updated even while muted.
size_t evaluate(EngineState& state, const Limits& limits, const Reading& reading,
                uint32_t now_s, AlertEvent* out, size_t max_out);

// Active alert codes, comma separated, for status messages and payloads.
size_t active_codes(const EngineState& state, char* out, size_t n);

bool is_active(const EngineState& state, AlertCode code);

// Look up a rule by its name (case-insensitive), ALERT_NONE if unknown.
AlertCode code_from_name(const char* name);

}  // namespace shire
