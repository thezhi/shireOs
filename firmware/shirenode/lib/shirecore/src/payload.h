// SPDX-License-Identifier: Apache-2.0
// JSON payloads sent from a ShireNode to ShireView (see docs/protocol.md).
#pragma once

#include <stddef.h>

#include "rules.h"
#include "shire_types.h"

namespace shire {

constexpr int kProtocolVersion = 1;

// One reading as a JSON object. Missing values are written as null.
// Returns the length, or 0 if the buffer is too small.
size_t encode_reading(char* out, size_t n, const char* device_id, const Reading& reading,
                      const EngineState& state);

// Wrap already-encoded readings (one JSON object per line in `lines`) as
// {"v":1,"device":"...","fw":"...","readings":[...]}.
size_t encode_batch(char* out, size_t n, const char* device_id, const char* const* objects,
                    size_t count);

}  // namespace shire
