# ShireNode wiring (LilyGO T-SIM7600)

Check every pin against your board revision and `firmware/shirenode/include/board.h` before soldering.

| Signal | ESP32 pin | Connects to | Notes |
| --- | --- | --- | --- |
| Probe supply enable | GPIO 18 | MOSFET switch gate | High = probes powered |
| Oxygen | GPIO 36 (ADC1) | DO board analog out | 0 to 3.0 V |
| pH | GPIO 39 (ADC1) | pH board analog out | 0 to 3.0 V |
| Temperature | GPIO 21 | DS18B20 data | 4.7 kΩ to 3.3 V |
| Level trigger | GPIO 22 | JSN-SR04T TRIG | |
| Level echo | GPIO 19 | JSN-SR04T ECHO | 5 V echo: use a 10 kΩ / 20 kΩ divider |
| Battery sense | GPIO 35 | on-board divider | ratio 2 |
| Modem | GPIO 26, 27, 4, 25 | SIM7600 RX, TX, PWRKEY, FLIGHT | on the board |

Power path: solar panel → CN3791 charger → 18650 pack → board battery input. The probes and their boards draw from the switched 3.3 V or 5 V rail through the MOSFET, so they are off during deep sleep.

Use ADC1 pins only for analog probes: ADC2 does not work while the radio is in use.
