// SPDX-License-Identifier: Apache-2.0
// ShireLink: the LTE Cat-1 modem (SIMCom SIM7600) for SMS and data.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace hal {

struct SmsMessage {
  char sender[20];
  char text[161];
};

// Power the modem on and wait for the mobile network. Returns false if the
// modem does not answer or no network is found within timeout_ms.
bool modem_begin(uint32_t timeout_ms);

// Open the data connection (needed only for uploads).
bool modem_data(const char* apn);

int16_t modem_rssi_dbm();

// Network time as Unix seconds, 0 if the network has not sent it.
uint32_t modem_unix_time();

bool modem_send_sms(const char* number, const char* text);

// Read unread SMS messages and delete them from the SIM. Returns the count.
size_t modem_read_sms(SmsMessage* out, size_t max);

// POST a JSON body with a bearer token through the modem's HTTP(S) stack.
// Returns the HTTP status code, or a negative number on modem errors.
int modem_http_post(bool https, const char* host, uint16_t port, const char* path,
                    const char* token, const char* body, size_t body_len);

void modem_power_off();

}  // namespace hal
