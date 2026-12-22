# ShireAlert rules

The defaults below suit tilapia in ponds and cages. Agree the limits for each site with the farmer and an aquaculture adviser. Change them on the station by SMS (`SET DO_CRIT 2.8`) and on the server with `shireview set-limit`.

| Code | Alert when | Clears when | Readings to confirm | Severity | Repeats every |
| --- | --- | --- | --- | --- | --- |
| DO_CRIT | oxygen below 3.0 mg/L | above 3.5 | 1 | critical | 30 min |
| DO_LOW | oxygen below 4.0 mg/L | above 4.5 | 2 | warning | 4 h |
| TEMP_HIGH | water above 32 C | below 31 | 2 | warning | 4 h |
| TEMP_LOW | water below 20 C | above 21 | 3 | warning | 12 h |
| PH_LOW | pH below 6.5 | above 6.7 | 3 | warning | 12 h |
| PH_HIGH | pH above 9.0 | below 8.8 | 3 | warning | 12 h |
| LEVEL_LOW | level below the site limit (off by default) | 5 cm above it | 3 | warning | 12 h |
| LEVEL_HIGH | level above the site limit (off by default) | 5 cm below it | 2 | critical | 2 h |
| BATT_LOW | battery below 3.5 V | above 3.6 | 3 | warning | 24 h |

Behaviour, the same on the station and the server:

* **Confirmation.** A warning needs 2 or 3 readings in a row, so one bad sample does not wake a farmer at night. Critical oxygen needs 2 readings in a row (readings come every 5 minutes once oxygen is low), so a single probe glitch does not send farmers to the water. The critical text is written to be safe at any hour: after dark it tells farmers to wait for first light.
* **Hysteresis.** An alert clears only when the value has moved back past the limit plus a margin, so it does not flicker on and off.
* **Escalation.** While DO_CRIT is active, DO_LOW messages are held back. When oxygen recovers past the critical limit but is still low, the farmer gets one "oxygen falling" message instead of "back to normal". If the value jumps straight back to normal, only one "back to normal" message is sent.
* **Pause.** `PAUSE 6` holds back warnings for 6 hours, for example during harvest. **Critical alerts are never paused.**
* **Sensor faults.** A fitted probe that reports an impossible value (for example a disconnected temperature probe) sends one "sensor fault" message and is ignored by the rules until it reads normally again.
* **Missing probes** (not fitted or not calibrated) are simply skipped.

ShireView also sends **OFFLINE** when a station has been silent for `offline_hours` (3 by default), and **ONLINE** when data comes back.

## Who gets what

| Recipient | Gets alerts from | Configured with |
| --- | --- | --- |
| Farmers | the station, by SMS, even without internet | SMS `ADD`, or `node_settings.h` |
| Watchers (extension officer, ShireCare, researchers) | ShireView | `shireview add-contact --role watcher` |
| Farmers at stations without an SMS plan | ShireView | `shireview add-site --sms-farmers` |

## Changing rules or messages

1. Edit `software/src/shirealert/spec/alert_rules.json` or `messages.json`.
2. Run `python3 tools/gen_firmware_tables.py` to regenerate the firmware table.
3. Run the tests: `make -C firmware/shirenode/test_host` and `cd software && pytest`. They check that every message fits one 160-character GSM-7 SMS and that the C++ and Python engines still agree.
4. Preview the texts with `shirealert preview --lang ny`.

The Chichewa texts are drafts. Please have a native speaker review them, preferably with farmers, before field use.
