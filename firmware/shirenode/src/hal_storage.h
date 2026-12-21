// SPDX-License-Identifier: Apache-2.0
// Flash storage: settings (NVS) and a queue of readings waiting to upload (LittleFS).
#pragma once

#include <stddef.h>

#include <shirecore.h>

namespace hal {

bool storage_begin();

bool config_load(shire::NodeConfig& cfg);  // false if missing or corrupt
bool config_save(shire::NodeConfig& cfg);  // seals the CRC first

// Readings waiting for upload, one JSON object per line. The oldest lines
// are dropped when the queue passes its size limit.
bool queue_push(const char* json_line);
size_t queue_count();

// Copy up to max_lines of the oldest lines into buf, one per row of
// row_len bytes. Returns the number of lines copied.
size_t queue_peek(char* buf, size_t row_len, size_t max_lines);

// Remove the n oldest lines after a successful upload.
bool queue_drop(size_t n);

}  // namespace hal
