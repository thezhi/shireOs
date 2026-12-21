// SPDX-License-Identifier: Apache-2.0
// Feed readings through the firmware alert engine and print the events.
// Used by software/tests/test_parity.py to prove the Python port matches.
//   input lines:  <now_s> <do_mgl> <temp_c> <ph> <level_cm> <batt_v>   ("nan" = not measured)
//   optional first line: "limit <CODE> <value|nan>" (any number of them), "mute <until_s>"
//   output lines: <type> <code|-> <metric> <value>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rules.h"

using namespace shire;

int main() {
  EngineState st;
  engine_reset(st);
  Limits limits;
  limits_defaults(limits);
  char line[256];
  static const char* types[] = {"", "raised", "repeat", "cleared", "fault"};
  while (fgets(line, sizeof(line), stdin)) {
    char code[32];
    char val[32];
    if (sscanf(line, "limit %31s %31s", code, val) == 2) {
      const AlertCode c = code_from_name(code);
      if (c != ALERT_NONE) limits.threshold[c] = strtof(val, nullptr);
      continue;
    }
    unsigned long mute = 0;
    if (sscanf(line, "mute %lu", &mute) == 1) {
      st.muted_until_s = static_cast<uint32_t>(mute);
      continue;
    }
    unsigned long now = 0;
    char f[METRIC_COUNT][32];
    if (sscanf(line, "%lu %31s %31s %31s %31s %31s", &now, f[0], f[1], f[2], f[3], f[4]) != 6) continue;
    Reading r;
    for (int m = 0; m < METRIC_COUNT; ++m) r.values[m] = strtof(f[m], nullptr);
    AlertEvent ev[16];
    const size_t n = evaluate(st, limits, r, static_cast<uint32_t>(now), ev, 16);
    for (size_t i = 0; i < n; ++i) {
      printf("%s %s %s %.4f\n", types[ev[i].type], ev[i].code == ALERT_NONE ? "-" : kRules[ev[i].code].name,
             kMetrics[ev[i].metric].key, static_cast<double>(ev[i].value));
    }
    printf("--\n");
  }
  return 0;
}
