# ShireOS software

One Python package (`shireos`, Python 3.10+) with four parts:

| Package | Command | What it does |
| --- | --- | --- |
| `shirealert` | `shirealert` | Alert rules and SMS texts (shared spec with the firmware) and SMS gateways |
| `shireview` | `shireview` | Ingest API for ShireNodes, watcher alerts, offline detection, dashboard, CSV |
| `shirebot` | `shirebot` | ShireBot ROV topside: gamepad control, simulator, inspection log, reports |
| `shireprotocol` | | The upload data format |

## Install

```bash
pip install -e ".[dev]"              # server, tests and linters
pip install -e ".[bot,joystick]"     # add ShireBot driving (pymavlink, pygame)
```

## Commands

```bash
shirealert preview --lang ny                 # every SMS text with its length
shirealert send-test --to +265...            # test the SMS gateway

shireview init
shireview add-site --slug nsanje-c2 --name "Nsanje Cluster 2" --district Nsanje --kind pond
shireview add-device --id SE-N1-0007 --site nsanje-c2
shireview add-contact --site nsanje-c2 --phone +265... --role watcher --lang en
shireview set-limit --site nsanje-c2 --code LEVEL_LOW --value 60
SHIREVIEW_ADMIN_PASSWORD=... shireview serve --port 8080
shireview check-offline                      # for cron, if the built-in check is off

shirebot drive --sim
shirebot inspect --site "Lakeside" --cage C3 --operator Chikondi --offline
shirebot report C3.jsonl --html C3.html --csv C3.csv
```

## Tests

```bash
pytest           # 48 tests, including the C++/Python parity test (needs make and g++)
ruff check src tests && ruff format --check src tests
```

See [../docs](../docs) for the protocol, alerts and deployment guides.
