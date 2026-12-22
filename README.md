# ShireOS

**Open-source software for ShireEye, low-cost early warning for small-scale fish farms.**

ShireOS runs the whole ShireEye system. A solar **ShireNode** station watches a pond or cage and sends a plain-language SMS to the farmer's basic phone when the water turns bad. A tethered **ShireBot** camera robot (ROV) checks cage nets and fish without a diver. Everything is built and repaired in Malawi by [Qubix Robotics](https://www.qubixrobotics.com), and every design is open so others can build on it.

> Status: **alpha, not yet field-validated.** The core logic is unit-tested and the server runs end to end, but the stations have not yet been calibrated in the field. Do not rely on ShireOS alone to protect fish until the field trials are complete.

## The ShireEye product family

Every product is named *Shire* plus what it does. The name comes from the Shire River, which flows from Lake Malawi to Chikwawa and Nsanje.

| Product | What it does | Technical description | Code |
| --- | --- | --- | --- |
| **ShireEye** | Early warning for fish farms | The whole system below | SE |
| **ShireNode** | A solar station that texts you when your water turns bad | ESP32 logger, ShireSense probes, ShirePower, ShireLink | SE-N1 |
| **ShireSense** | Probes that read your water | Dissolved oxygen, pH, temperature, water level | SE-S1 |
| **ShirePower** | Runs on sunlight | Solar panel, charger, Li-ion battery | SE-P1 |
| **ShireLink** | Works on ordinary phone networks | SIM7600 LTE Cat-1 modem: SMS and data | SE-L1 |
| **ShireBot** | Checks your cages without a diver | Tethered inspection ROV running ArduSub | SE-B1 |
| **ShireCam** | Clear pictures in low light | Low-light camera and lights on ShireBot | SE-C1 |
| **ShireTether** | 50 m reach from shore or boat | Tether and topside link | SE-T1 |
| **ShireOS** | One open software for every Shire device | This repository | 0.1.1 |
| **ShireAlert** | Plain alerts in Chichewa and English | SMS alert rules and gateways | service |
| **ShireView** | Your farm's data on any phone or PC | Web dashboard, API, CSV export | service |
| **ShireCare** | Trained technicians who install, check and repair | Service run by trained technicians | service |

See [docs/naming.md](docs/naming.md) for the brand and model-code rules.

## How it works

```mermaid
flowchart LR
  subgraph pond["Pond or cage"]
    S[ShireSense probes] --> N[ShireNode<br/>ESP32 + ShireOS]
  end
  N -- "SMS alert (works without internet)" --> F[Farmer's basic phone]
  F -- "SMS commands: STATUS, PAUSE 6" --> N
  N -- "readings over LTE (HTTPS)" --> V[ShireView server]
  V -- "ShireAlert SMS" --> W[Extension officer / ShireCare]
  V --> D[Dashboard and CSV for researchers]
  B[ShireBot ROV] -- "MAVLink + video over ShireTether" --> T[ShireBot topside]
  T --> R[Cage inspection report]
```

* **Alerts do not depend on the internet.** The ShireNode runs the ShireAlert rules itself and texts the farmer directly.
* **ShireView adds what a station cannot do alone.** It keeps the history, alerts watchers, and notices when a station goes silent.
* **One rule book.** Alert limits and SMS texts live in one JSON spec. The firmware tables are generated from it, and a test proves that the C++ and Python engines raise identical alerts.

## Repository layout

| Path | Contents |
| --- | --- |
| [`firmware/shirenode/`](firmware/shirenode) | ShireNode firmware (PlatformIO, ESP32 + SIM7600); `lib/shirecore` is the hardware-free core, tested on a PC |
| [`software/`](software) | Python package: `shirealert` (rules, SMS), `shireview` (server and dashboard), `shirebot` (ROV topside), `shireprotocol` |
| [`software/src/shirealert/spec/`](software/src/shirealert/spec) | **The single source of truth** for alert rules and SMS texts |
| [`hardware/`](hardware) | Bills of materials and wiring for ShireNode and ShireBot |
| [`docs/`](docs) | Architecture, protocol, alerts, calibration, deployment, ShireBot guide |
| [`tools/`](tools) | Table generator and a station simulator |

## Quick start

**Core firmware tests** (any PC with a C++ compiler):

```bash
make -C firmware/shirenode/test_host
```

**Build and flash a ShireNode** ([details](firmware/shirenode/README.md)):

```bash
pip install platformio
cp firmware/shirenode/include/node_settings.example.h firmware/shirenode/include/node_settings.h  # then edit
pio run -d firmware/shirenode -t upload
```

**Run ShireView and feed it simulated data:**

```bash
pip install -e "software[dev]"
export SHIREVIEW_DB=demo.sqlite3
shireview init
shireview add-site --slug nsanje-c2 --name "Nsanje Cluster 2" --district Nsanje --kind pond
shireview add-device --id SE-N1-0007 --site nsanje-c2        # prints the station token
shireview add-contact --site nsanje-c2 --phone +265000000001 --role watcher
SHIREVIEW_ADMIN_PASSWORD=change-me shireview serve --port 8080 &
python3 tools/simulate_node.py --url http://127.0.0.1:8080 --device SE-N1-0007 --token <token> --hours 48 --crash
# open http://127.0.0.1:8080 and log in as admin / change-me
```

**Practise driving ShireBot** with a gamepad and the simulator:

```bash
pip install -e "software[bot,joystick]"
shirebot drive --sim
```

**Run every test:**

```bash
cd software && pytest
```

## Documentation

* [Architecture](docs/architecture.md): how the parts fit, power budget, design choices
* [Protocol](docs/protocol.md): data format, HTTP API and SMS commands
* [Alerts](docs/alerts.md): the rules, default limits and how to change them
* [Calibration](docs/calibration.md): oxygen, pH and water-level calibration in the field
* [Deployment](docs/deployment.md): running ShireView on a server or a Raspberry Pi
* [ShireBot guide](docs/shirebot.md): ArduSub set-up, driving and cage inspections
* [Naming](docs/naming.md): the ShireEye brand and model codes
* [Roadmap](docs/roadmap.md)

## Licences

| What | Licence |
| --- | --- |
| Firmware and software | [Apache-2.0](LICENSE) |
| Hardware designs (`hardware/`) | [CERN-OHL-W-2.0](LICENSES/CERN-OHL-W-2.0.txt) |
| Documentation (`docs/`) | [CC BY 4.0](LICENSES/CC-BY-4.0.txt) |

ShireBot's flight controller runs [ArduSub](https://www.ardusub.com/), which has its own licence (GPL-3.0) and is not part of this repository.

## Contributing

Farmers, technicians, students and engineers are all welcome. Read [CONTRIBUTING.md](CONTRIBUTING.md) and our [Code of Conduct](CODE_OF_CONDUCT.md). Report security problems privately, as [SECURITY.md](SECURITY.md) explains.

The Chichewa SMS texts are drafts and need review by native speakers. That is a good first contribution.

---

ShireEye and ShireOS are developed by Qubix Robotics in Blantyre and Lilongwe, Malawi.
