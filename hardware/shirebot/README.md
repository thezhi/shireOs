# ShireBot (SE-B1) hardware

A tethered inspection ROV for cage nets and fish, built from widely used open ROV components and a frame made at Qubix. Hardware designs in this folder are licensed under [CERN-OHL-W-2.0](../../LICENSES/CERN-OHL-W-2.0.txt).

* Parts list: [bom.csv](bom.csv). Prices are 2026 desk estimates in USD before freight and duty, so replace them with quotes. Commercial ROVs in this class cost from about USD 5,200.
* Software: the flight controller runs ArduSub; the topside is `shirebot` in this repository. See [docs/shirebot.md](../../docs/shirebot.md).
* Frame and hull: HDPE sheet or 3D-printed parts. Drawings will be added under `frame/` after the pool tests.

## Before every dive

1. Inspect the O-rings and penetrators; grease the O-rings lightly.
2. Do a vacuum or bubble test on the main enclosure.
3. Check the tether for cuts.
4. Check thruster directions in shallow water before going deep.
