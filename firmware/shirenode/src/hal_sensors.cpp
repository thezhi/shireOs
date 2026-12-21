// SPDX-License-Identifier: Apache-2.0
#include "hal_sensors.h"

#include <Arduino.h>
#include <DallasTemperature.h>
#include <OneWire.h>

#include "board.h"

namespace hal {

namespace {

constexpr uint8_t kMaxSamples = 15;
constexpr uint32_t kEchoTimeoutUs = 30000;  // about 5 m

OneWire one_wire(ONEWIRE_PIN);
DallasTemperature dallas(&one_wire);

float read_mv(uint8_t pin) { return static_cast<float>(analogReadMilliVolts(pin)); }

float read_echo_us() {
  digitalWrite(LEVEL_TRIG_PIN, LOW);
  delayMicroseconds(5);
  digitalWrite(LEVEL_TRIG_PIN, HIGH);
  delayMicroseconds(20);  // JSN-SR04T needs at least 10 us
  digitalWrite(LEVEL_TRIG_PIN, LOW);
  const unsigned long us = pulseIn(LEVEL_ECHO_PIN, HIGH, kEchoTimeoutUs);
  return us ? static_cast<float>(us) : NAN;
}

float median_or_fault(float* values, uint8_t n) {
  const float m = shire::median(values, n);
  return isnan(m) ? shire::kFaultValue : m;
}

}  // namespace

void sensors_begin() {
  pinMode(PROBE_POWER_PIN, OUTPUT);
  digitalWrite(PROBE_POWER_PIN, LOW);
  analogReadResolution(12);
  analogSetPinAttenuation(DO_ADC_PIN, ADC_11db);
  analogSetPinAttenuation(PH_ADC_PIN, ADC_11db);
  analogSetPinAttenuation(BATT_ADC_PIN, ADC_11db);
  pinMode(LEVEL_TRIG_PIN, OUTPUT);
  pinMode(LEVEL_ECHO_PIN, INPUT);
  dallas.begin();
  dallas.setResolution(12);
}

shire::RawReading read_probes(const shire::NodeConfig& cfg, uint8_t samples, uint32_t warmup_ms) {
  using namespace shire;
  const uint8_t sensors_mask = cfg.sensors;
  if (samples == 0) samples = 1;
  if (samples > kMaxSamples) samples = kMaxSamples;
  RawReading raw;

  digitalWrite(PROBE_POWER_PIN, HIGH);
  delay(warmup_ms);

  if (sensors_mask & SENSOR_TEMP) {
    float t[kMaxSamples];
    for (uint8_t i = 0; i < samples; ++i) {
      dallas.requestTemperatures();
      const float c = dallas.getTempCByIndex(0);
      t[i] = (c == DEVICE_DISCONNECTED_C) ? NAN : c;
    }
    raw.temp_c = median_or_fault(t, samples);
  }

  float a[kMaxSamples];
  if (sensors_mask & SENSOR_DO) {
    for (uint8_t i = 0; i < samples; ++i) {
      a[i] = read_mv(DO_ADC_PIN);
      delay(20);
    }
    raw.do_mv = median_or_fault(a, samples);
  }
  if (sensors_mask & SENSOR_PH) {
    for (uint8_t i = 0; i < samples; ++i) {
      a[i] = read_mv(PH_ADC_PIN);
      delay(20);
    }
    raw.ph_mv = median_or_fault(a, samples);
  }
  if (sensors_mask & SENSOR_LEVEL) {
    // The water temperature is a fair estimate of the air just above it.
    const float air_c = in_range(METRIC_TEMP, raw.temp_c) ? raw.temp_c : NAN;
    for (uint8_t i = 0; i < samples; ++i) {
      a[i] = distance_cm_from_echo_us(read_echo_us(), air_c);
      delay(60);  // let echoes die away
    }
    raw.distance_cm = median_or_fault(a, samples);
  }

  digitalWrite(PROBE_POWER_PIN, LOW);

  if (sensors_mask & SENSOR_BATT) {
    for (uint8_t i = 0; i < samples; ++i) a[i] = read_mv(BATT_ADC_PIN) / 1000.0f;
    raw.batt_v = battery_from_adc(shire::median(a, samples), cfg.batt_divider);
    if (isnan(raw.batt_v)) raw.batt_v = kFaultValue;
  }
  return raw;
}

}  // namespace hal
