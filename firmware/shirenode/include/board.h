// SPDX-License-Identifier: Apache-2.0
// Pin map for ShireNode boards. Check every pin against your board revision
// before wiring: LilyGO has changed pins between board versions.
#pragma once

#if defined(SHIRE_BOARD_LILYGO_T_SIM7600)
// LilyGO T-SIM7600 (ESP32-WROVER-B with a SIMCom SIM7600 LTE Cat-1 modem).
#define SHIRE_BOARD_NAME "LilyGO T-SIM7600"
#define MODEM_TX_PIN 27
#define MODEM_RX_PIN 26
#define MODEM_PWRKEY_PIN 4
#define MODEM_FLIGHT_PIN 25  // high = radio on
#define MODEM_DTR_PIN 32
#define BATT_ADC_PIN 35      // on-board divider, ratio 2
#define BOARD_LED_PIN 12
#else
#error "No ShireNode board selected. Add -DSHIRE_BOARD_... to build_flags in platformio.ini."
#endif

// Probe connections on the ShireNode carrier board (SE-N1). ADC1 pins only:
// ADC2 cannot be used while the radio is active.
#define PROBE_POWER_PIN 18   // high switches the probe supply MOSFET on
#define DO_ADC_PIN 36        // DFRobot Gravity analog DO board (SEN0237) output
#define PH_ADC_PIN 39        // DFRobot Gravity analog pH board output
#define ONEWIRE_PIN 21       // DS18B20 waterproof temperature probe (4.7k pull-up)
#define LEVEL_TRIG_PIN 22    // JSN-SR04T waterproof ultrasonic sensor
#define LEVEL_ECHO_PIN 19    // through a 5 V to 3.3 V divider
