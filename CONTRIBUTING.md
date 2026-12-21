# Contributing to ShireOS

Thank you for helping fish farmers. Farmers, technicians, students and engineers are all welcome.

## Ways to help

* **Chichewa review.** The Chichewa SMS texts in `software/src/shirealert/spec/messages.json` are drafts. Native speakers, especially those who work with farmers, can make them clearer.
* **Field reports.** Tell us what happened at a real pond: missed alerts, false alarms, probe problems. Open an issue with the station id and dates.
* **Code, hardware and docs.** Pick an issue labelled `good first issue`, or something on the [roadmap](docs/roadmap.md).

## Development set-up

```bash
git clone https://github.com/thezhi/shireos.git && cd shireos
make -C firmware/shirenode/test_host              # firmware core tests
pip install -e "software[dev]" && (cd software && pytest)
pip install platformio && pio run -d firmware/shirenode   # ESP32 build
```

## Rules of the road

1. **One rule book.** Alert rules and SMS texts change only in `software/src/shirealert/spec/`. Run `python3 tools/gen_firmware_tables.py` afterwards and commit the generated header too.
2. **Tests with changes.** New logic in `shirecore` needs a host test; new Python code needs a pytest. The parity test must stay green.
3. **Keep SMS short and plain.** Every message must fit one 160-character GSM-7 SMS and tell the farmer what to do.
4. **No secrets.** Never commit `node_settings.h`, tokens or real phone numbers.
5. **Style.** C++17, two-space indent; Python formatted with `ruff format`, checked with `ruff check`.
6. **Licences.** By contributing you agree that your code is licensed under Apache-2.0, hardware under CERN-OHL-W-2.0, and docs under CC BY 4.0. Add an SPDX line to new files.

## Pull requests

* Keep each PR to one change and explain why it helps farmers or technicians.
* Describe how you tested it, on a PC, on a bench or in the field.
* CI must pass: spec check, firmware core tests, ESP32 build, Python tests and lint.
