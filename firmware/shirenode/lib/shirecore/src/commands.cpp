// SPDX-License-Identifier: Apache-2.0
#include "commands.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "messages.h"

namespace shire {

namespace {

constexpr size_t kMaxTokens = 5;
constexpr size_t kTokenLen = 24;

size_t tokenize(const char* text, char tokens[kMaxTokens][kTokenLen]) {
  size_t count = 0;
  const char* p = text;
  while (*p && count < kMaxTokens) {
    while (*p && isspace(static_cast<unsigned char>(*p))) ++p;
    if (!*p) break;
    size_t len = 0;
    while (*p && !isspace(static_cast<unsigned char>(*p))) {
      if (len + 1 < kTokenLen) tokens[count][len++] = static_cast<char>(toupper(static_cast<unsigned char>(*p)));
      ++p;
    }
    tokens[count][len] = '\0';
    ++count;
  }
  while (*p && isspace(static_cast<unsigned char>(*p))) ++p;
  return *p ? kMaxTokens + 1 : count;  // too many words
}

bool parse_float(const char* s, float* out) {
  char* end = nullptr;
  const double v = strtod(s, &end);
  if (end == s || *end != '\0') return false;
  *out = static_cast<float>(v);
  return is_number(*out);
}

bool parse_uint(const char* s, uint16_t lo, uint16_t hi, uint16_t* out) {
  char* end = nullptr;
  const long v = strtol(s, &end, 10);
  if (end == s || *end != '\0' || v < lo || v > hi) return false;
  *out = static_cast<uint16_t>(v);
  return true;
}

bool parse_lang(const char* s, Lang* out) {
  if (strcmp(s, "EN") == 0 || strcmp(s, "ENGLISH") == 0) {
    *out = LANG_EN;
    return true;
  }
  if (strcmp(s, "NY") == 0 || strcmp(s, "CHICHEWA") == 0 || strcmp(s, "CHEWA") == 0) {
    *out = LANG_NY;
    return true;
  }
  return false;
}

}  // namespace

bool parse_command(const char* text, Command& out) {
  out = Command();
  if (!text) return false;
  char t[kMaxTokens][kTokenLen];
  const size_t n = tokenize(text, t);
  if (n == 0 || n > kMaxTokens) return false;
  const char* verb = t[0];

  if (strcmp(verb, "HELP") == 0 && n == 1) out.type = CMD_HELP;
  else if (strcmp(verb, "STATUS") == 0 && n == 1) out.type = CMD_STATUS;
  else if (strcmp(verb, "LIMITS") == 0 && n == 1) out.type = CMD_LIMITS;
  else if (strcmp(verb, "RESUME") == 0 && n == 1) out.type = CMD_RESUME;
  else if (strcmp(verb, "LANG") == 0 && n == 2) {
    if (!parse_lang(t[1], &out.lang)) return false;
    out.type = CMD_LANG;
  } else if (strcmp(verb, "PAUSE") == 0 && n == 2) {
    if (!parse_uint(t[1], 1, 72, &out.number)) return false;
    out.type = CMD_PAUSE;
  } else if (strcmp(verb, "INTERVAL") == 0 && n == 2) {
    if (!parse_uint(t[1], 5, 120, &out.number)) return false;
    out.type = CMD_INTERVAL;
  } else if (strcmp(verb, "SET") == 0 && n == 3) {
    out.code = code_from_name(t[1]);
    if (out.code == ALERT_NONE) return false;
    if (strcmp(t[2], "OFF") == 0) {
      out.value = NAN;
    } else {
      if (!parse_float(t[2], &out.value)) return false;
      const RuleDef& rule = kRules[out.code];
      if (!in_range(rule.metric, out.value)) return false;
    }
    out.type = CMD_SET;
  } else if (strcmp(verb, "ADD") == 0 && n >= 2 && n <= 4) {
    if (!normalize_phone(t[1], out.phone, sizeof(out.phone))) return false;
    for (size_t i = 2; i < n; ++i) {
      if (strcmp(t[i], "ADMIN") == 0) out.role = ROLE_ADMIN;
      else if (strcmp(t[i], "FARMER") == 0) out.role = ROLE_FARMER;
      else if (!parse_lang(t[i], &out.lang)) return false;
    }
    out.type = CMD_ADD;
  } else if (strcmp(verb, "REMOVE") == 0 && n == 2) {
    if (!normalize_phone(t[1], out.phone, sizeof(out.phone))) return false;
    out.type = CMD_REMOVE;
  } else if (strcmp(verb, "CAL") == 0 && (n == 2 || n == 3)) {
    if (strcmp(t[1], "DO") == 0 && n == 2) out.cal = CAL_DO_SAT;
    else if (strcmp(t[1], "DO0") == 0 && n == 2) out.cal = CAL_DO_ZERO;
    else if (strcmp(t[1], "PH7") == 0 && n == 2) out.cal = CAL_PH7;
    else if (strcmp(t[1], "PH4") == 0 && n == 2) out.cal = CAL_PH4;
    else if (strcmp(t[1], "LEVEL") == 0 && n == 3) {
      if (!parse_float(t[2], &out.value) || out.value < 0.0f || out.value > 1000.0f) return false;
      out.cal = CAL_LEVEL;
    } else {
      return false;
    }
    out.type = CMD_CAL;
  } else {
    return false;
  }
  return true;
}

bool command_allowed(CmdType type, Role role) {
  if (role == ROLE_ADMIN) return type != CMD_UNKNOWN;
  if (role == ROLE_FARMER) {
    return type == CMD_HELP || type == CMD_STATUS || type == CMD_LIMITS || type == CMD_LANG ||
           type == CMD_PAUSE || type == CMD_RESUME;
  }
  return false;
}

CommandResult apply_command(NodeConfig& cfg, EngineState& state, const char* sender,
                            const char* text, uint32_t now_s, const Reading& last,
                            const RawReading& raw, char* reply, size_t n) {
  CommandResult result;
  if (n) reply[0] = '\0';
  const Role role = role_of(cfg, sender);
  if (role == ROLE_NONE) return result;  // ignore strangers: no reply, no cost
  result.handled = true;

  Command cmd;
  if (!parse_command(text, cmd)) {
    snprintf(reply, n, "ShireNode: command not understood. Send HELP for the list.");
    return result;
  }
  if (!command_allowed(cmd.type, role)) {
    snprintf(reply, n, "ShireNode: only a ShireCare technician can do that.");
    return result;
  }

  switch (cmd.type) {
    case CMD_HELP:
      snprintf(reply, n, role == ROLE_ADMIN
                             ? "STATUS, LIMITS, LANG EN|NY, PAUSE h, RESUME, SET CODE v|OFF, INTERVAL m, "
                               "ADD phone [NY] [ADMIN], REMOVE phone, CAL DO|DO0|PH7|PH4|LEVEL cm"
                             : "Send STATUS, LIMITS, LANG EN or LANG NY, PAUSE hours, RESUME.");
      break;
    case CMD_STATUS:
      format_status(reply, n, cfg.site_name, last, state);
      break;
    case CMD_LIMITS:
      format_limits(reply, n, cfg.limits);
      break;
    case CMD_LANG: {
      const int i = find_contact(cfg, sender);
      cfg.contacts[i].lang = cmd.lang;
      result.config_changed = true;
      snprintf(reply, n, cmd.lang == LANG_NY ? "ShireNode: mauthenga adzabwera m'Chichewa."
                                             : "ShireNode: alerts will come in English.");
      break;
    }
    case CMD_PAUSE:
      state.muted_until_s = now_s + static_cast<uint32_t>(cmd.number) * 3600u;
      snprintf(reply, n, "ShireNode: warnings paused for %u h. Critical alerts are still sent.",
               static_cast<unsigned>(cmd.number));
      break;
    case CMD_RESUME:
      state.muted_until_s = 0;
      snprintf(reply, n, "ShireNode: alerts resumed.");
      break;
    case CMD_SET:
      cfg.limits.threshold[cmd.code] = cmd.value;
      result.config_changed = true;
      if (isnan(cmd.value)) {
        snprintf(reply, n, "ShireNode: %s switched off.", kRules[cmd.code].name);
      } else {
        snprintf(reply, n, "ShireNode: %s set to %g.", kRules[cmd.code].name, static_cast<double>(cmd.value));
      }
      break;
    case CMD_INTERVAL:
      cfg.sample_minutes = cmd.number;
      if (cfg.alarm_sample_minutes > cfg.sample_minutes) cfg.alarm_sample_minutes = cfg.sample_minutes;
      result.config_changed = true;
      snprintf(reply, n, "ShireNode: reading every %u minutes.", static_cast<unsigned>(cmd.number));
      break;
    case CMD_ADD:
      if (add_contact(cfg, cmd.phone, cmd.lang, cmd.role)) {
        result.config_changed = true;
        snprintf(reply, n, "ShireNode: %s added as %s.", cmd.phone, cmd.role == ROLE_ADMIN ? "admin" : "farmer");
      } else {
        snprintf(reply, n, "ShireNode: contact list full (%u). REMOVE one first.", static_cast<unsigned>(kMaxContacts));
      }
      break;
    case CMD_REMOVE: {
      const Role target = role_of(cfg, cmd.phone);
      if (target == ROLE_NONE) {
        snprintf(reply, n, "ShireNode: %s is not on the list.", cmd.phone);
      } else if (target == ROLE_ADMIN && admin_count(cfg) <= 1) {
        snprintf(reply, n, "ShireNode: cannot remove the last admin.");
      } else {
        remove_contact(cfg, cmd.phone);
        result.config_changed = true;
        snprintf(reply, n, "ShireNode: %s removed.", cmd.phone);
      }
      break;
    }
    case CMD_CAL:
      switch (cmd.cal) {
        case CAL_DO_SAT:
          if (!is_number(raw.do_mv) || !is_number(raw.temp_c)) {
            snprintf(reply, n, "ShireNode: CAL DO needs oxygen and temperature probes working.");
            return result;
          }
          cfg.do_cal.sat_mv = raw.do_mv;
          cfg.do_cal.sat_temp_c = raw.temp_c;
          snprintf(reply, n, "ShireNode: oxygen saturation set at %.0f mV, %.1f C.", static_cast<double>(raw.do_mv),
                   static_cast<double>(raw.temp_c));
          break;
        case CAL_DO_ZERO:
          if (!is_number(raw.do_mv)) {
            snprintf(reply, n, "ShireNode: oxygen probe not reading.");
            return result;
          }
          cfg.do_cal.zero_mv = raw.do_mv;
          snprintf(reply, n, "ShireNode: oxygen zero set at %.0f mV.", static_cast<double>(raw.do_mv));
          break;
        case CAL_PH7:
        case CAL_PH4:
          if (!is_number(raw.ph_mv)) {
            snprintf(reply, n, "ShireNode: pH probe not reading.");
            return result;
          }
          if (cmd.cal == CAL_PH7) cfg.ph_cal.mv7 = raw.ph_mv;
          else cfg.ph_cal.mv4 = raw.ph_mv;
          cfg.ph_cal.temp_c = is_number(raw.temp_c) ? raw.temp_c : 25.0f;
          snprintf(reply, n, "ShireNode: pH %d buffer set at %.0f mV.", cmd.cal == CAL_PH7 ? 7 : 4,
                   static_cast<double>(raw.ph_mv));
          break;
        case CAL_LEVEL:
          if (!is_number(raw.distance_cm)) {
            snprintf(reply, n, "ShireNode: level sensor not reading.");
            return result;
          }
          cfg.level_mount_cm = raw.distance_cm + cmd.value;
          cfg.sensors |= SENSOR_LEVEL;
          snprintf(reply, n, "ShireNode: level set to %.0f cm now.", static_cast<double>(cmd.value));
          break;
        default:
          break;
      }
      result.config_changed = true;
      break;
    default:
      break;
  }
  return result;
}

}  // namespace shire
