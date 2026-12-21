// SPDX-License-Identifier: Apache-2.0
// ShireNode settings, stored as one blob in flash and checked with a CRC.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "calibration.h"
#include "generated_tables.h"
#include "rules.h"

namespace shire {

constexpr uint16_t kConfigMagic = 0x5345;  // "SE"
constexpr uint16_t kConfigLayout = 1;      // bump when NodeConfig changes
constexpr size_t kMaxContacts = 6;
constexpr size_t kPhoneLen = 17;           // "+" + up to 15 digits + NUL

enum Role : uint8_t { ROLE_NONE = 0, ROLE_FARMER = 1, ROLE_ADMIN = 2 };

enum SensorBit : uint8_t {
  SENSOR_DO = 1u << METRIC_DO,
  SENSOR_TEMP = 1u << METRIC_TEMP,
  SENSOR_PH = 1u << METRIC_PH,
  SENSOR_LEVEL = 1u << METRIC_LEVEL,
  SENSOR_BATT = 1u << METRIC_BATT,
};

struct Contact {
  char phone[kPhoneLen];  // E.164, empty when the slot is free
  uint8_t lang;           // Lang
  uint8_t role;           // Role
};

struct NodeConfig {
  uint16_t magic;
  uint16_t layout;
  char device_id[16];           // e.g. SE-N1-0007
  char site_name[21];           // shown in every SMS, at most 20 characters
  uint16_t sample_minutes;      // normal sampling interval
  uint16_t alarm_sample_minutes;// interval while any alert is active
  uint16_t upload_every;        // send data after this many samples
  float altitude_m;             // for oxygen saturation
  uint8_t sensors;              // SensorBit mask of fitted probes
  Limits limits;
  DoCalibration do_cal;
  PhCalibration ph_cal;
  float level_mount_cm;         // level sensor height above the pond floor
  float batt_divider;           // battery voltage / ADC voltage
  Contact contacts[kMaxContacts];
  char apn[24];
  char server_host[48];
  uint16_t server_port;
  char server_path[40];
  char device_token[48];
  uint32_t crc;
};

void config_defaults(NodeConfig& cfg);
uint32_t crc32(const uint8_t* data, size_t len, uint32_t crc = 0);
void config_seal(NodeConfig& cfg);
bool config_valid(const NodeConfig& cfg);

// Phone numbers are stored in E.164 form. Malawi local numbers
// (0999123456) get the +265 prefix. Returns false if the input is not a number.
bool normalize_phone(const char* in, char* out, size_t n, const char* country_code = "265");

int find_contact(const NodeConfig& cfg, const char* phone);
Role role_of(const NodeConfig& cfg, const char* phone);
size_t admin_count(const NodeConfig& cfg);
bool add_contact(NodeConfig& cfg, const char* phone, Lang lang, Role role);
bool remove_contact(NodeConfig& cfg, const char* phone);

// Safe bounded copy that always NUL-terminates.
void copy_str(char* dst, size_t n, const char* src);

}  // namespace shire
