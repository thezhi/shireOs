# ShireNode (SE-N1) hardware

A solar water-quality station that floats on a pond or hangs from a cage walkway. Hardware designs in this folder are licensed under [CERN-OHL-W-2.0](../../LICENSES/CERN-OHL-W-2.0.txt).

* Parts list: [bom.csv](bom.csv). Prices are 2026 desk estimates in USD before freight and duty. Replace them with supplier quotes.
* Wiring: [wiring.md](wiring.md)
* Enclosure: 3D-printed in PETG or ASA at Qubix. STL and STEP files will be added under `enclosure/` after the Phase 1 prototype.

## Design rules

* **Field-repairable.** Most electronic parts and the probes are imported; the enclosure, mounts and brackets are printed or cut at the makerspace, and the station is assembled and repaired in Malawi. Keep spare probes and membranes in country.
* **Probe supply switched off between readings.** This saves power and slows electrode wear.
* **Above the flood line.** Mount the electronics box at least 50 cm above the highest water mark, with the probes on a cable.
* **Theft-resistant.** Use a dull colour, a locked mount and farmer custody. Keep at least one spare station and spare probe sets per deployment; add a spare per cluster as the network grows.
