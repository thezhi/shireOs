// SPDX-License-Identifier: Apache-2.0
#include "messages.h"

#include <stdio.h>
#include <string.h>

namespace shire {

namespace {

// Append src to out at *len, never overflowing n.
void append(char* out, size_t n, size_t* len, const char* src) {
  while (*src && *len + 1 < n) out[(*len)++] = *src++;
  out[*len] = '\0';
}

const char* label_for(Metric metric, Lang lang) {
  return lang == LANG_NY ? kMetrics[metric].label_ny : kMetrics[metric].label_en;
}

}  // namespace

size_t format_value(char* out, size_t n, Metric metric, float value) {
  if (n == 0) return 0;
  if (!is_number(value)) {
    snprintf(out, n, "--");
  } else {
    snprintf(out, n, "%.*f", static_cast<int>(kMetrics[metric].decimals), static_cast<double>(value));
  }
  return strlen(out);
}

size_t fill_template(char* out, size_t n, const char* tmpl, const char* site, Metric metric,
                     float value, Lang lang) {
  if (n == 0) return 0;
  size_t len = 0;
  out[0] = '\0';
  char value_str[16];
  format_value(value_str, sizeof(value_str), metric, value);
  for (const char* p = tmpl; *p && len + 1 < n;) {
    if (*p == '{') {
      const char* end = strchr(p, '}');
      if (end) {
        const size_t key_len = static_cast<size_t>(end - p - 1);
        const char* key = p + 1;
        const char* rep = nullptr;
        if (key_len == 4 && strncmp(key, "site", 4) == 0) rep = site;
        else if (key_len == 5 && strncmp(key, "value", 5) == 0) rep = value_str;
        else if (key_len == 4 && strncmp(key, "unit", 4) == 0) rep = kMetrics[metric].unit;
        else if (key_len == 5 && strncmp(key, "label", 5) == 0) rep = label_for(metric, lang);
        else if (key_len == 6 && strncmp(key, "metric", 6) == 0) rep = label_for(metric, lang);
        if (rep) {
          append(out, n, &len, rep);
          p = end + 1;
          continue;
        }
      }
    }
    out[len++] = *p++;
    out[len] = '\0';
  }
  // Tidy " ( mg/L)" style gaps left by empty units, e.g. "(7.2 )" for pH.
  for (char* q = strstr(out, " )"); q; q = strstr(out, " )")) {
    memmove(q, q + 1, strlen(q + 1) + 1);
    --len;
  }
  return len;
}

size_t format_event(char* out, size_t n, const AlertEvent& event, const char* site, Lang lang) {
  if (lang >= LANG_COUNT) lang = LANG_EN;
  MsgId id;
  switch (event.type) {
    case EVT_CLEARED:
      id = MSG_CLEARED;
      break;
    case EVT_FAULT:
      id = MSG_SENSOR_FAULT;
      break;
    default:
      id = static_cast<MsgId>(event.code);
      break;
  }
  return fill_template(out, n, kMessages[lang][id], site, event.metric, event.value, lang);
}

size_t format_status(char* out, size_t n, const char* site, const Reading& r,
                     const EngineState& state) {
  char v[METRIC_COUNT][16];
  for (uint8_t m = 0; m < METRIC_COUNT; ++m)
    format_value(v[m], sizeof(v[m]), static_cast<Metric>(m), r.values[m]);
  char alerts[96];
  active_codes(state, alerts, sizeof(alerts));
  snprintf(out, n, "ShireNode %s: O2 %s mg/L, %s C, pH %s, level %s cm, batt %s V. Alerts: %s.", site,
           v[METRIC_DO], v[METRIC_TEMP], v[METRIC_PH], v[METRIC_LEVEL], v[METRIC_BATT],
           alerts[0] ? alerts : "none");
  return strlen(out);
}

size_t format_limits(char* out, size_t n, const Limits& limits) {
  if (n == 0) return 0;
  size_t len = 0;
  out[0] = '\0';
  append(out, n, &len, "Limits:");
  for (uint8_t i = 0; i < ALERT_COUNT; ++i) {
    char item[32];
    const float t = limits.threshold[i];
    if (isnan(t)) {
      snprintf(item, sizeof(item), " %s off", kRules[i].name);
    } else {
      snprintf(item, sizeof(item), " %s %g", kRules[i].name, static_cast<double>(t));
    }
    append(out, n, &len, item);
  }
  return len;
}

}  // namespace shire
