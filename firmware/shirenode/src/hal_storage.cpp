// SPDX-License-Identifier: Apache-2.0
#include "hal_storage.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>

namespace hal {

namespace {

constexpr const char* kQueuePath = "/queue.jsonl";
constexpr const char* kTempPath = "/queue.tmp";
constexpr size_t kQueueMaxBytes = 96 * 1024;  // about a week of 15-minute readings (each record is about 150 bytes)
constexpr const char* kPrefsNamespace = "shireos";
constexpr const char* kConfigKey = "cfg";

// Copy the queue, skipping the first `skip` lines.
bool rewrite_without_first(size_t skip) {
  File in = LittleFS.open(kQueuePath, FILE_READ);
  if (!in) return false;
  File out = LittleFS.open(kTempPath, FILE_WRITE);
  if (!out) {
    in.close();
    return false;
  }
  size_t line = 0;
  while (in.available()) {
    String s = in.readStringUntil('\n');
    if (line++ < skip || s.length() == 0) continue;
    out.print(s);
    out.print('\n');
  }
  in.close();
  out.close();
  LittleFS.remove(kQueuePath);
  return LittleFS.rename(kTempPath, kQueuePath);
}

}  // namespace

bool storage_begin() { return LittleFS.begin(true); }  // format on first use

bool config_load(shire::NodeConfig& cfg) {
  Preferences prefs;
  if (!prefs.begin(kPrefsNamespace, true)) return false;
  const size_t len = prefs.getBytesLength(kConfigKey);
  bool ok = false;
  if (len == sizeof(cfg)) {
    prefs.getBytes(kConfigKey, &cfg, sizeof(cfg));
    ok = shire::config_valid(cfg);
  }
  prefs.end();
  return ok;
}

bool config_save(shire::NodeConfig& cfg) {
  shire::config_seal(cfg);
  Preferences prefs;
  if (!prefs.begin(kPrefsNamespace, false)) return false;
  const size_t written = prefs.putBytes(kConfigKey, &cfg, sizeof(cfg));
  prefs.end();
  return written == sizeof(cfg);
}

bool queue_push(const char* json_line) {
  File f = LittleFS.open(kQueuePath, FILE_APPEND);
  if (!f) return false;
  f.print(json_line);
  f.print('\n');
  const size_t size = f.size();
  f.close();
  if (size > kQueueMaxBytes) {
    // Drop the oldest quarter so the station keeps its most recent data.
    const size_t lines = queue_count();
    rewrite_without_first(lines / 4 + 1);
  }
  return true;
}

size_t queue_count() {
  File f = LittleFS.open(kQueuePath, FILE_READ);
  if (!f) return 0;
  size_t n = 0;
  while (f.available()) {
    if (f.read() == '\n') ++n;
  }
  f.close();
  return n;
}

size_t queue_peek(char* buf, size_t row_len, size_t max_lines) {
  File f = LittleFS.open(kQueuePath, FILE_READ);
  if (!f) return 0;
  size_t n = 0;
  while (f.available() && n < max_lines) {
    String s = f.readStringUntil('\n');
    if (s.length() == 0) continue;
    if (s.length() >= row_len) continue;  // corrupt or oversized line
    shire::copy_str(buf + n * row_len, row_len, s.c_str());
    ++n;
  }
  f.close();
  return n;
}

bool queue_drop(size_t n) {
  if (n == 0) return true;
  if (n >= queue_count()) return LittleFS.remove(kQueuePath);
  return rewrite_without_first(n);
}

}  // namespace hal
