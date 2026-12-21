# ShireNode firmware

ShireOS firmware for the ShireNode (SE-N1) solar water-quality station: an ESP32 with a SIMCom SIM7600 LTE Cat-1 modem (LilyGO T-SIM7600 board), ShireSense probes and a solar battery pack.

## Layout

| Path | Contents |
| --- | --- |
| `lib/shirecore/` | Hardware-free core: calibration, ShireAlert rules, SMS commands, JSON payloads, settings. Tested on a PC. |
| `lib/shirecore/src/generated_tables.h` | Alert rules and SMS texts **generated** from `software/src/shirealert/spec`. Do not edit by hand. |
| `src/hal_sensors.*` | ShireSense probe drivers: oxygen and pH (ADC), DS18B20 temperature, JSN-SR04T level, battery |
| `src/hal_modem.*` | ShireLink modem: network, SMS in and out, HTTPS upload through the modem's HTTP stack |
| `src/hal_storage.*` | Settings in NVS flash (with CRC) and the upload queue in LittleFS |
| `src/main.cpp` | Wake, measure, alert, queue, upload, sleep |
| `include/board.h` | Pin map. **Check it against your board revision.** |
| `include/node_settings.example.h` | First-boot settings; copy to `node_settings.h` (git-ignored) |
| `test_host/` | PC tests of the core, and the replay tool used by the parity test |

## Build and flash

```bash
pip install platformio
cd firmware/shirenode
cp include/node_settings.example.h include/node_settings.h
# edit node_settings.h: device id, site name, admin phone, APN, server, token
pio run                    # build
pio run -t upload          # flash over USB
pio device monitor         # serial console at 115200
```

Get the device token from the server: `shireview add-device --id SE-N1-0007 --site <slug>`.

## First boot and the serial console

On first boot the station writes the settings from `node_settings.h` to flash. After that, settings change by SMS (see [protocol.md](../../docs/protocol.md)), so the file is only needed for provisioning.

For 10 seconds after every power-on (not after deep sleep), the serial console accepts the SMS commands as the first admin. Typing keeps it open. Use it on the bench to calibrate probes and check readings:

```
STATUS
CAL PH7
LIMITS
```

## Tests without hardware

```bash
make -C test_host                         # 43 test cases
make -C test_host CXXFLAGS="-std=c++17 -g -fsanitize=address,undefined"
```

## Wiring

See [hardware/shirenode](../../hardware/shirenode/README.md). In short: probes on ADC1 pins 36 and 39, DS18B20 on GPIO 21 with a 4.7 kΩ pull-up, the JSN-SR04T on GPIO 22 and 19 (echo through a divider), and the probe supply switched by a MOSFET on GPIO 18.

## Known limits

* The SIM7600 does not verify the server certificate by default (see [deployment.md](../../docs/deployment.md)).
* Incoming SMS are read only while the modem is on (at least once an hour), so replies can take up to an hour.
* If there is no network, alerts are retried at the next wake-up; they are not queued one by one.
