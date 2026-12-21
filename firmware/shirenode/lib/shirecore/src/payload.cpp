// SPDX-License-Identifier: Apache-2.0
#include "payload.h"

#include <stdio.h>
#include <string.h>

namespace shire {

namespace {

bool put(char* out, size_t n, size_t* len, const char* fmt_text) {
  const size_t add = strlen(fmt_text);
  if (*len + add + 1 > n) return false;
  memcpy(out + *len, fmt_text, add + 1);
  *len += add;
  return true;
}

bool put_number(char* out, size_t n, size_t* len, const char* key, float v, int decimals) {
  char item[48];
  if (is_number(v)) {
    snprintf(item, sizeof(item), ",\"%s\":%.*f", key, decimals, static_cast<double>(v));
  } else {
    snprintf(item, sizeof(item), ",\"%s\":null", key);
  }
  return put(out, n, len, item);
}

// Device ids are restricted to safe characters, so no JSON escaping is needed.
bool safe_id(const char* s) {
  if (!s || !*s) return false;
  for (const char* p = s; *p; ++p) {
    const char c = *p;
    const bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' ||
                    c == '_' || c == '.';
    if (!ok) return false;
  }
  return true;
}

}  // namespace

size_t encode_reading(char* out, size_t n, const char* device_id, const Reading& r,
                      const EngineState& state) {
  if (n == 0 || !safe_id(device_id)) return 0;
  size_t len = 0;
  out[0] = '\0';
  char head[96];
  snprintf(head, sizeof(head), "{\"seq\":%lu,\"ts\":%lu", static_cast<unsigned long>(r.seq),
           static_cast<unsigned long>(r.ts));
  bool ok = put(out, n, &len, head);
  for (uint8_t m = 0; m < METRIC_COUNT && ok; ++m) {
    // One more decimal than shown in SMS, for analysis.
    ok = put_number(out, n, &len, kMetrics[m].key, r.values[m], kMetrics[m].decimals + 1);
  }
  if (ok) {
    char rssi[24];
    if (r.rssi != 0) snprintf(rssi, sizeof(rssi), ",\"rssi\":%d", static_cast<int>(r.rssi));
    else snprintf(rssi, sizeof(rssi), ",\"rssi\":null");
    ok = put(out, n, &len, rssi);
  }
  if (ok) ok = put(out, n, &len, ",\"alerts\":[");
  bool first = true;
  for (uint8_t i = 0; i < ALERT_COUNT && ok; ++i) {
    if (!state.alerts[i].active) continue;
    char item[24];
    snprintf(item, sizeof(item), "%s\"%s\"", first ? "" : ",", kRules[i].name);
    ok = put(out, n, &len, item);
    first = false;
  }
  if (ok) {
    char tail[32];
    snprintf(tail, sizeof(tail), "],\"faults\":%u}", static_cast<unsigned>(state.fault_mask));
    ok = put(out, n, &len, tail);
  }
  if (!ok) {
    out[0] = '\0';
    return 0;
  }
  return len;
}

size_t encode_batch(char* out, size_t n, const char* device_id, const char* const* objects,
                    size_t count) {
  if (n == 0 || !safe_id(device_id)) return 0;
  size_t len = 0;
  out[0] = '\0';
  char head[96];
  snprintf(head, sizeof(head), "{\"v\":%d,\"device\":\"%s\",\"fw\":\"%s\",\"readings\":[", kProtocolVersion,
           device_id, kFirmwareVersion);
  bool ok = put(out, n, &len, head);
  for (size_t i = 0; i < count && ok; ++i) {
    if (i) ok = put(out, n, &len, ",");
    if (ok) ok = put(out, n, &len, objects[i]);
  }
  if (ok) ok = put(out, n, &len, "]}");
  if (!ok) {
    out[0] = '\0';
    return 0;
  }
  return len;
}

}  // namespace shire
