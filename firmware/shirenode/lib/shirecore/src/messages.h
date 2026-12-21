// SPDX-License-Identifier: Apache-2.0
// ShireAlert SMS texts for the ShireNode.
#pragma once

#include <stddef.h>

#include "generated_tables.h"
#include "rules.h"
#include "shire_types.h"

namespace shire {

constexpr size_t kSmsMax = 160;  // one GSM-7 SMS

// Value with the metric's number of decimals, or "--" when missing.
size_t format_value(char* out, size_t n, Metric metric, float value);

// Fill a template: {site} {value} {unit} {label} {metric}.
size_t fill_template(char* out, size_t n, const char* tmpl, const char* site, Metric metric,
                     float value, Lang lang);

// The SMS for one alert event in the contact's language.
size_t format_event(char* out, size_t n, const AlertEvent& event, const char* site, Lang lang);

// Reply to STATUS: latest values and active alerts.
size_t format_status(char* out, size_t n, const char* site, const Reading& reading,
                     const EngineState& state);

// Reply to LIMITS: current thresholds, "off" for switched-off rules.
size_t format_limits(char* out, size_t n, const Limits& limits);

}  // namespace shire
