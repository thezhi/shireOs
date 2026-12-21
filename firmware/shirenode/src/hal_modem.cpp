// SPDX-License-Identifier: Apache-2.0
// The modem type comes from build_flags (TINY_GSM_MODEM_SIM7600).
#include "hal_modem.h"

#include <Arduino.h>
#include <TinyGsmClient.h>

#include <shirecore.h>

#include "board.h"

namespace hal {

namespace {

HardwareSerial& serial_at = Serial1;
TinyGsm modem(serial_at);
bool powered = false;

void pulse_power_key() {
  pinMode(MODEM_PWRKEY_PIN, OUTPUT);
  digitalWrite(MODEM_PWRKEY_PIN, LOW);
  delay(100);
  digitalWrite(MODEM_PWRKEY_PIN, HIGH);
  delay(500);  // SIM7600: PWRKEY high pulse of at least 100 ms
  digitalWrite(MODEM_PWRKEY_PIN, LOW);
}

// Read lines from the modem until OK or ERROR. Calls on_line for others.
template <typename F>
bool read_until_ok(uint32_t timeout_ms, F on_line) {
  const uint32_t start = millis();
  while (millis() - start < timeout_ms) {
    if (!serial_at.available()) {
      delay(5);
      continue;
    }
    String line = serial_at.readStringUntil('\n');
    line.trim();
    if (line.length() == 0) continue;
    if (line == "OK") return true;
    if (line == "ERROR" || line.startsWith("+CMS ERROR")) return false;
    on_line(line);
  }
  return false;
}

}  // namespace

bool modem_begin(uint32_t timeout_ms) {
  pinMode(MODEM_FLIGHT_PIN, OUTPUT);
  digitalWrite(MODEM_FLIGHT_PIN, HIGH);
  serial_at.begin(115200, SERIAL_8N1, MODEM_RX_PIN, MODEM_TX_PIN);
  if (!modem.testAT(1000)) {
    pulse_power_key();
    if (!modem.testAT(15000)) return false;
  }
  powered = true;
  if (!modem.init()) return false;
  modem.sendAT(GF("+CTZU=1"));  // take time and zone from the network
  modem.waitResponse();
  modem.sendAT(GF("+CMGF=1"));  // SMS text mode
  modem.waitResponse();
  modem.sendAT(GF("+CSCS=\"GSM\""));
  modem.waitResponse();
  return modem.waitForNetwork(timeout_ms);
}

bool modem_data(const char* apn) {
  if (modem.isGprsConnected()) return true;
  return modem.gprsConnect(apn, "", "");
}

int16_t modem_rssi_dbm() { return shire::csq_to_dbm(modem.getSignalQuality()); }

uint32_t modem_unix_time() {
  int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
  float tz = 0.0f;
  if (!modem.getNetworkTime(&year, &month, &day, &hour, &minute, &second, &tz)) return 0;
  return shire::unix_time(year, month, day, hour, minute, second, tz);
}

bool modem_send_sms(const char* number, const char* text) {
  if (!number || !number[0]) return false;
  return modem.sendSMS(String(number), String(text));
}

size_t modem_read_sms(SmsMessage* out, size_t max) {
  int indexes[8];
  size_t count = 0;
  bool expect_text = false;
  modem.sendAT(GF("+CMGL=\"REC UNREAD\""));
  read_until_ok(10000, [&](const String& line) {
    if (line.startsWith("+CMGL:")) {
      // +CMGL: 3,"REC UNREAD","+265999123456","","27/07/01,08:30:00+08"
      expect_text = false;
      if (count >= max || count >= 8) return;
      const int index = line.substring(6).toInt();
      const int q1 = line.indexOf('"', line.indexOf(',', line.indexOf(',') + 1));
      const int q2 = line.indexOf('"', q1 + 1);
      if (q1 < 0 || q2 < 0) return;
      shire::copy_str(out[count].sender, sizeof(out[count].sender), line.substring(q1 + 1, q2).c_str());
      out[count].text[0] = '\0';
      indexes[count] = index;
      expect_text = true;
    } else if (expect_text) {
      shire::copy_str(out[count].text, sizeof(out[count].text), line.c_str());
      ++count;
      expect_text = false;
    }
  });
  for (size_t i = 0; i < count; ++i) {
    modem.sendAT(GF("+CMGD="), indexes[i]);
    modem.waitResponse(5000);
  }
  return count;
}

int modem_http_post(bool https, const char* host, uint16_t port, const char* path, const char* token,
                    const char* body, size_t body_len) {
  char url[160];
  snprintf(url, sizeof(url), "%s://%s:%u%s", https ? "https" : "http", host, static_cast<unsigned>(port), path);
  modem.sendAT(GF("+HTTPTERM"));  // clear a session left from an earlier failure
  modem.waitResponse(2000);
  modem.sendAT(GF("+HTTPINIT"));
  if (modem.waitResponse(10000) != 1) return -1;
  int status = -2;
  modem.sendAT(GF("+HTTPPARA=\"URL\",\""), url, GF("\""));
  if (modem.waitResponse(5000) != 1) goto done;
  modem.sendAT(GF("+HTTPPARA=\"CONTENT\",\"application/json\""));
  if (modem.waitResponse(5000) != 1) goto done;
  modem.sendAT(GF("+HTTPPARA=\"USERDATA\",\"Authorization: Bearer "), token, GF("\""));
  if (modem.waitResponse(5000) != 1) goto done;
  modem.sendAT(GF("+HTTPDATA="), static_cast<int>(body_len), GF(",10000"));
  if (modem.waitResponse(10000, GF("DOWNLOAD")) != 1) {
    status = -3;
    goto done;
  }
  serial_at.write(reinterpret_cast<const uint8_t*>(body), body_len);
  if (modem.waitResponse(10000) != 1) {
    status = -4;
    goto done;
  }
  modem.sendAT(GF("+HTTPACTION=1"));  // 1 = POST
  if (modem.waitResponse(5000) != 1) {
    status = -5;
    goto done;
  }
  // URC: +HTTPACTION: 1,<status>,<length>
  if (modem.waitResponse(60000, GF("+HTTPACTION:")) == 1) {
    const String rest = serial_at.readStringUntil('\n');
    const int comma = rest.indexOf(',');
    status = comma >= 0 ? rest.substring(comma + 1).toInt() : -6;
  } else {
    status = -7;
  }
done:
  modem.sendAT(GF("+HTTPTERM"));
  modem.waitResponse(5000);
  return status;
}

void modem_power_off() {
  if (!powered) return;
  modem.gprsDisconnect();
  modem.poweroff();
  digitalWrite(MODEM_FLIGHT_PIN, LOW);
  powered = false;
}

}  // namespace hal
