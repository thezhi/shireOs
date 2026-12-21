// SPDX-License-Identifier: Apache-2.0
#include "config.h"

#include <ctype.h>
#include <string.h>

namespace shire {

void copy_str(char* dst, size_t n, const char* src) {
  if (n == 0) return;
  if (!src) src = "";
  size_t i = 0;
  for (; i + 1 < n && src[i]; ++i) dst[i] = src[i];
  dst[i] = '\0';
}

void config_defaults(NodeConfig& cfg) {
  memset(static_cast<void*>(&cfg), 0, sizeof(cfg));  // also clears padding, so the CRC is stable
  cfg.magic = kConfigMagic;
  cfg.layout = kConfigLayout;
  copy_str(cfg.device_id, sizeof(cfg.device_id), "SE-N1-0000");
  copy_str(cfg.site_name, sizeof(cfg.site_name), "ShireNode");
  cfg.sample_minutes = 15;
  cfg.alarm_sample_minutes = 5;
  cfg.upload_every = 4;
  cfg.altitude_m = 474.0f;  // Lake Malawi surface
  cfg.sensors = SENSOR_DO | SENSOR_TEMP | SENSOR_PH | SENSOR_BATT;
  limits_defaults(cfg.limits);
  cfg.do_cal = DoCalibration();
  cfg.ph_cal = PhCalibration();
  cfg.level_mount_cm = NAN;
  cfg.batt_divider = 2.0f;
  copy_str(cfg.apn, sizeof(cfg.apn), "internet");
  cfg.server_port = 443;
  copy_str(cfg.server_path, sizeof(cfg.server_path), "/api/v1/readings");
}

uint32_t crc32(const uint8_t* data, size_t len, uint32_t crc) {
  crc = ~crc;
  for (size_t i = 0; i < len; ++i) {
    crc ^= data[i];
    for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

void config_seal(NodeConfig& cfg) {
  cfg.crc = crc32(reinterpret_cast<const uint8_t*>(&cfg), offsetof(NodeConfig, crc));
}

bool config_valid(const NodeConfig& cfg) {
  if (cfg.magic != kConfigMagic || cfg.layout != kConfigLayout) return false;
  return cfg.crc == crc32(reinterpret_cast<const uint8_t*>(&cfg), offsetof(NodeConfig, crc));
}

bool normalize_phone(const char* in, char* out, size_t n, const char* country_code) {
  if (!in || n < 2) return false;
  char digits[20];
  size_t d = 0;
  bool plus = false;
  for (const char* p = in; *p; ++p) {
    const unsigned char c = static_cast<unsigned char>(*p);
    if (c == '+' && d == 0 && !plus) {
      plus = true;
    } else if (isdigit(c)) {
      if (d >= sizeof(digits) - 1) return false;
      digits[d++] = static_cast<char>(c);
    } else if (c == ' ' || c == '-' || c == '(' || c == ')') {
      continue;
    } else {
      return false;
    }
  }
  digits[d] = '\0';
  char e164[20];
  const size_t cc_len = strlen(country_code);
  if (plus) {
    copy_str(e164, sizeof(e164), digits);
  } else if (d >= 2 && digits[0] == '0' && digits[1] == '0') {
    copy_str(e164, sizeof(e164), digits + 2);  // 00 international prefix
  } else if (d >= 1 && digits[0] == '0') {
    if (cc_len + d - 1 >= sizeof(e164)) return false;
    copy_str(e164, sizeof(e164), country_code);
    copy_str(e164 + cc_len, sizeof(e164) - cc_len, digits + 1);
  } else if (d >= cc_len && strncmp(digits, country_code, cc_len) == 0) {
    copy_str(e164, sizeof(e164), digits);
  } else if (d == 9) {  // local number written without the leading 0
    copy_str(e164, sizeof(e164), country_code);
    copy_str(e164 + cc_len, sizeof(e164) - cc_len, digits);
  } else {
    copy_str(e164, sizeof(e164), digits);
  }
  const size_t len = strlen(e164);
  if (len < 8 || len > 15) return false;
  if (len + 2 > n) return false;
  out[0] = '+';
  copy_str(out + 1, n - 1, e164);
  return true;
}

int find_contact(const NodeConfig& cfg, const char* phone) {
  char norm[kPhoneLen];
  if (!normalize_phone(phone, norm, sizeof(norm))) return -1;
  for (size_t i = 0; i < kMaxContacts; ++i) {
    if (cfg.contacts[i].phone[0] && strcmp(cfg.contacts[i].phone, norm) == 0) return static_cast<int>(i);
  }
  return -1;
}

Role role_of(const NodeConfig& cfg, const char* phone) {
  const int i = find_contact(cfg, phone);
  return i < 0 ? ROLE_NONE : static_cast<Role>(cfg.contacts[i].role);
}

size_t admin_count(const NodeConfig& cfg) {
  size_t count = 0;
  for (size_t i = 0; i < kMaxContacts; ++i)
    if (cfg.contacts[i].phone[0] && cfg.contacts[i].role == ROLE_ADMIN) ++count;
  return count;
}

bool add_contact(NodeConfig& cfg, const char* phone, Lang lang, Role role) {
  char norm[kPhoneLen];
  if (!normalize_phone(phone, norm, sizeof(norm))) return false;
  int slot = find_contact(cfg, norm);
  if (slot < 0) {
    for (size_t i = 0; i < kMaxContacts; ++i) {
      if (!cfg.contacts[i].phone[0]) {
        slot = static_cast<int>(i);
        break;
      }
    }
  }
  if (slot < 0) return false;  // list full
  copy_str(cfg.contacts[slot].phone, kPhoneLen, norm);
  cfg.contacts[slot].lang = lang;
  cfg.contacts[slot].role = role;
  return true;
}

bool remove_contact(NodeConfig& cfg, const char* phone) {
  const int i = find_contact(cfg, phone);
  if (i < 0) return false;
  memset(static_cast<void*>(&cfg.contacts[i]), 0, sizeof(Contact));
  return true;
}

}  // namespace shire
