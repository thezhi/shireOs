# Roadmap

## 0.1 (now): foundation

- [x] ShireNode core: calibration, ShireAlert rules, SMS commands, payloads, host tests
- [x] ShireNode firmware for ESP32 + SIM7600 (deep sleep, flash queue, SMS, HTTPS upload)
- [x] One rule book shared by firmware and server, with a parity test
- [x] ShireView: ingest API, watcher alerts, offline detection, dashboard, CSV
- [x] ShireBot topside: gamepad control, simulator, inspection log, reports
- [x] 0.1.1: critical oxygen needs two readings; night-safe critical SMS; ShireView `remove-contact`
- [ ] Bench test of a fully assembled ShireNode, and measure the power budget

## 0.2: field pilot

- [ ] Field calibration against a reference meter at 10 sites (milestone MS4)
- [ ] Chichewa SMS texts reviewed with farmers
- [ ] Server certificate check on the SIM7600 (SSL context)
- [ ] Over-the-air firmware updates
- [ ] Farmer read-only dashboard links per site
- [ ] Simple fish-loss and feed records in ShireView, for a footprint per kilogram of fish (pilot month 5)
- [ ] Data export for open research repositories (pilot month 11)
- [ ] A7670 modem support (TinyGSM `TINY_GSM_MODEM_A7672X`)

## Later

- [ ] Optical oxygen probe option
- [ ] ShireBot snapshot capture inside `shirebot inspect`
