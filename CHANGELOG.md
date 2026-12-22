# Changelog

All notable changes are listed here. Versions follow [Semantic Versioning](https://semver.org/).

## [0.1.1] - 2026-12-22

### Changed
- Critical oxygen (DO_CRIT) now needs 2 readings in a row, so one probe glitch does not send farmers to the water. The station samples every 5 minutes while a breach waits for its confirming reading, so the delay stays at about 5 minutes.
- The critical oxygen SMS is safe at any hour: after dark it tells farmers to wait for first light (English; Chichewa draft to be reviewed).
- ShireView `remove-contact` command deletes a phone number from a site, on request or at handover.
- Docs: offline storage is about a week, parts are mostly imported, spares guidance, NOTICE names Qubix Limited (trading as Qubix Robotics).

## [0.1.0] - 2026-12-21

First public version.

### Added
- ShireNode firmware for ESP32 + SIM7600: probes, deep-sleep duty cycle, flash queue, SMS alerts and commands, HTTPS upload.
- `shirecore`: hardware-free core with 43 PC test cases (calibration, rules, commands, payloads).
- Shared ShireAlert spec (rules and English/Chichewa SMS texts) with a firmware table generator.
- ShireView server: ingest API, watcher alerts, offline detection, dashboard, CSV export, admin CLI.
- ShireBot topside: gamepad control for ArduSub, simulator, inspection log, HTML/CSV cage reports.
- Parity test proving the C++ and Python alert engines agree.
- Docs, bills of materials, CI.
