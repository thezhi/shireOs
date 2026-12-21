# Changelog

All notable changes are listed here. Versions follow [Semantic Versioning](https://semver.org/).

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
