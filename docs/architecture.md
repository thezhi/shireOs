# Architecture

ShireOS has three running parts and one shared rule book.

```mermaid
flowchart TB
  spec[(shirealert/spec<br/>alert_rules.json<br/>messages.json)]
  gen[tools/gen_firmware_tables.py]
  spec --> gen --> core
  spec --> pyalert

  subgraph node["ShireNode (ESP32)"]
    hal[hal_sensors / hal_modem / hal_storage]
    core[shirecore<br/>calibration, rules, SMS commands, payloads]
    main[main.cpp<br/>wake, measure, alert, queue, sleep]
    hal --- main --- core
  end

  subgraph server["ShireView (Python)"]
    api[FastAPI ingest API]
    pyalert[shirealert<br/>same rules in Python]
    db[(SQLite)]
    dash[Dashboard and CSV]
    api --> pyalert
    api --> db --> dash
  end

  subgraph bot["ShireBot topside (Python)"]
    ctl[shirebot.control + vehicle]
    insp[inspection log + report]
  end

  main -- "HTTPS JSON batches" --> api
  main -- "SMS" --> farmer((Farmer))
  pyalert -- "SMS via gateway" --> watcher((Extension officer, ShireCare))
  ctl -- "MAVLink" --> ardusub[[ArduSub on ShireBot]]
```

## ShireNode duty cycle

The station sleeps almost all the time. Each wake-up it:

1. switches the probe supply on, waits 3 s, and takes 7 samples of each fitted probe (medians remove spikes);
2. applies calibrations: temperature-compensated oxygen saturation (Benson and Krause, APHA 4500-O, corrected for altitude) and Nernst-compensated pH;
3. runs the ShireAlert rules (confirmation counts, hysteresis, repeats, escalation from DO_LOW to DO_CRIT);
4. appends the reading to a flash queue (LittleFS, about a month of data);
5. switches the modem on **only** if there is an alert to send or an upload is due (every 4 samples by default). It then sends SMS, reads incoming SMS commands, uploads queued readings, and switches the modem off;
6. sleeps for 15 minutes, or 5 minutes while any alert is active.

State that must survive deep sleep (alert states, sequence number, clock) lives in RTC memory. Settings live in NVS flash with a CRC.

### Power budget (estimate, to be measured in Phase 1)

| State | Current | Time per hour | Charge per hour |
| --- | --- | --- | --- |
| Deep sleep (ESP32 + modem off) | about 0.2 mA | 59 min | 0.2 mAh |
| Measuring (ESP32 + probes) | about 80 mA | 4 x 6 s | 0.5 mAh |
| Modem: network, SMS, upload | about 500 mA average | 90 s | 12.5 mAh |
| **Total** | | | **about 13 mAh, or about 0.3 Ah per day** |

A 10 W panel and a 2 x 18650 pack (about 6 Ah) give several cloudy days of reserve. The modem dominates, which is why uploads are batched.

## Why the station sends SMS itself

Rural data coverage is patchy and servers fail. Oxygen crashes happen before dawn and can kill a pond in hours. Plain SMS reaches any phone, so the rule engine runs on the station. ShireView repeats alerts to watchers and catches stations that go silent.

## One rule book

`software/src/shirealert/spec/alert_rules.json` and `messages.json` define every rule and SMS text. `tools/gen_firmware_tables.py` turns them into `generated_tables.h` for the firmware. CI fails if the header is stale. `software/tests/test_parity.py` replays random water-quality sequences through the compiled C++ engine and the Python engine and requires identical alerts, down to 32-bit float rounding.

## Security

* Each station has its own random token. ShireView stores only its SHA-256 hash.
* Uploads use HTTPS through the SIM7600's HTTP stack. The modem does not verify the server certificate by default; see [deployment.md](deployment.md) for options.
* SMS commands are accepted only from phone numbers on the station's contact list. Admin commands (limits, calibration, contacts) need an admin number.
* `node_settings.h`, which holds tokens and phone numbers, is git-ignored.
* The dashboard needs a password and shows no phone numbers.
