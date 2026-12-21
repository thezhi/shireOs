// SPDX-License-Identifier: Apache-2.0
// SMS commands that farmers and ShireCare technicians send to a ShireNode.
//
//   Anyone on the contact list:  STATUS, LIMITS, LANG EN|NY, PAUSE <hours>, RESUME, HELP
//   Admins (technicians) also:    SET <CODE> <value>|OFF, INTERVAL <minutes>,
//                                 ADD <phone> [EN|NY] [ADMIN], REMOVE <phone>,
//                                 CAL DO | CAL DO0 | CAL PH7 | CAL PH4 | CAL LEVEL <cm>
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "config.h"
#include "rules.h"
#include "shire_types.h"

namespace shire {

enum CmdType : uint8_t {
  CMD_UNKNOWN = 0,
  CMD_HELP,
  CMD_STATUS,
  CMD_LIMITS,
  CMD_LANG,
  CMD_PAUSE,
  CMD_RESUME,
  CMD_SET,
  CMD_INTERVAL,
  CMD_ADD,
  CMD_REMOVE,
  CMD_CAL,
};

enum CalTarget : uint8_t { CAL_NONE = 0, CAL_DO_SAT, CAL_DO_ZERO, CAL_PH7, CAL_PH4, CAL_LEVEL };

struct Command {
  CmdType type = CMD_UNKNOWN;
  AlertCode code = ALERT_NONE;  // SET
  float value = NAN;            // SET (NAN = OFF), CAL LEVEL
  uint16_t number = 0;          // PAUSE hours, INTERVAL minutes
  Lang lang = LANG_EN;          // LANG, ADD
  Role role = ROLE_FARMER;      // ADD
  CalTarget cal = CAL_NONE;     // CAL
  char phone[kPhoneLen] = {0};  // ADD, REMOVE
};

// Parse one SMS. Case and extra spaces do not matter. Returns false for
// anything that is not a valid command (out.type is then CMD_UNKNOWN).
bool parse_command(const char* text, Command& out);

bool command_allowed(CmdType type, Role role);

struct CommandResult {
  bool handled = false;         // false: ignore the message (unknown sender)
  bool config_changed = false;  // true: save the configuration
};

// Run a command from `sender` and write the SMS reply. `last` and `raw` are
// the most recent processed and raw readings (used by STATUS and CAL).
CommandResult apply_command(NodeConfig& cfg, EngineState& state, const char* sender,
                            const char* text, uint32_t now_s, const Reading& last,
                            const RawReading& raw, char* reply, size_t n);

}  // namespace shire
