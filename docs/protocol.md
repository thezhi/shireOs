# Protocol

## Upload: ShireNode to ShireView

`POST /api/v1/readings` with `Authorization: Bearer <device token>` and a JSON body:

```json
{
  "v": 1,
  "device": "SE-N1-0007",
  "fw": "0.1.0",
  "readings": [
    {"seq": 42, "ts": 1798761600, "do_mgl": 3.84, "temp_c": 28.04, "ph": 7.31, "level_cm": null,
     "batt_v": 3.987, "rssi": -79, "alerts": ["DO_LOW"], "faults": 0}
  ]
}
```

| Field | Meaning |
| --- | --- |
| `v` | Protocol version, currently 1 |
| `device` | Station serial; must match the token |
| `seq` | Reading number, increasing; the server ignores repeats of the same `seq` |
| `ts` | Unix time in seconds; 0 when the station has no network time yet (the server uses the arrival time) |
| `do_mgl`, `temp_c`, `ph`, `level_cm`, `batt_v` | Values; `null` when the probe is not fitted or not calibrated |
| `rssi` | Mobile signal in dBm, `null` if unknown |
| `alerts` | Alert codes active on the station |
| `faults` | Bit mask of probes reporting impossible values (bit 0 oxygen, 1 temperature, 2 pH, 3 level, 4 battery) |

A batch holds 1 to 200 readings; the firmware sends up to 16 at a time. Response:

```json
{"accepted": 15, "duplicates": 1, "alerts": ["DO_LOW"]}
```

Errors: `401` missing or unknown token, `403` token for another device, `422` invalid body.

## Other ShireView endpoints

All of these need the admin login (HTTP Basic, user `admin`).

| Method and path | Returns |
| --- | --- |
| `GET /healthz` | `ok` (no login) |
| `GET /api/v1/sites` | Sites with the latest reading, active alerts and faults |
| `GET /api/v1/sites/{slug}/readings?days=7` | Readings as JSON |
| `GET /sites/{slug}/readings.csv?days=30` | Readings as CSV |
| `GET /`, `GET /sites/{slug}` | Dashboard pages |

## SMS commands to a ShireNode

Send these by SMS to the station's number. Case does not matter. Strangers get no reply. The station reads its messages when its modem is next on (at least once an hour), so replies can take up to an hour.

| Command | Who | Effect |
| --- | --- | --- |
| `STATUS` | anyone on the list | Latest readings and active alerts |
| `LIMITS` | anyone on the list | Current alert limits |
| `LANG EN` / `LANG NY` | anyone on the list | Your alerts in English or Chichewa |
| `PAUSE 6` | anyone on the list | Pause **warnings** for 1 to 72 hours (critical alerts still come) |
| `RESUME` | anyone on the list | End a pause |
| `HELP` | anyone on the list | List of commands |
| `SET DO_CRIT 2.8` | admin | Change a limit; `SET LEVEL_HIGH OFF` switches a rule off |
| `INTERVAL 10` | admin | Read every 5 to 120 minutes |
| `ADD 0999123456 NY` | admin | Add a farmer (add `ADMIN` for a technician); at most 6 contacts |
| `REMOVE 0999123456` | admin | Remove a contact (the last admin cannot be removed) |
| `CAL DO` | admin | Probe in air-saturated water: set the 100% saturation point |
| `CAL DO0` | admin | Probe in zero-oxygen solution: set the zero point (optional) |
| `CAL PH7`, `CAL PH4` | admin | Probe in pH 7 or pH 4 buffer |
| `CAL LEVEL 110` | admin | The water is 110 cm deep now: set the level sensor height |

The same commands work on the USB serial console for 10 seconds after power-on, as the first admin.

Phone numbers are stored in E.164 form. Malawi local numbers such as `0999123456` become `+265999123456`.
