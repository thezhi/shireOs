# Deploying ShireView

ShireView is one Python process and one SQLite file. It runs on a small cloud server or a Raspberry Pi with internet access.

## Install

```bash
sudo apt install python3-venv
python3 -m venv /opt/shireos && . /opt/shireos/bin/activate
pip install "git+https://github.com/thezhi/shireos.git#subdirectory=software"
export SHIREVIEW_DB=/var/lib/shireview/shireview.sqlite3
shireview init
```

## Settings (environment variables)

| Variable | Purpose | Default |
| --- | --- | --- |
| `SHIREVIEW_DB` | SQLite file | `shireview.sqlite3` |
| `SHIREVIEW_ADMIN_PASSWORD` | Dashboard password for user `admin`; the dashboard stays closed without it | none |
| `SHIREVIEW_OFFLINE_CHECK_S` | How often to look for silent stations, in seconds (0 = off) | 300 |
| `SHIREALERT_GATEWAY` | `console`, `africastalking` or `webhook` | `console` |
| `AT_USERNAME`, `AT_API_KEY`, `AT_SENDER_ID`, `AT_SANDBOX` | Africa's Talking account | |
| `SHIREALERT_WEBHOOK_URL`, `SHIREALERT_WEBHOOK_TOKEN` | Your own SMS service | |

Check that your SMS provider delivers to Airtel Malawi and TNM numbers before going live, and send a test with `shirealert send-test --to +265...`.

## Run as a service (systemd)

```ini
# /etc/systemd/system/shireview.service
[Unit]
Description=ShireView
After=network-online.target

[Service]
User=shireview
EnvironmentFile=/etc/shireview.env
ExecStart=/opt/shireos/bin/shireview serve --host 127.0.0.1 --port 8080
Restart=always

[Install]
WantedBy=multi-user.target
```

Keep secrets in `/etc/shireview.env`, readable only by root and the `shireview` user.

## HTTPS

Put a reverse proxy with automatic certificates in front, for example Caddy:

```
shireview.example.org {
    reverse_proxy 127.0.0.1:8080
}
```

The SIM7600 encrypts the upload but does not check the server certificate by default. To check it, load your CA certificate into the modem (AT+CCERTDOWN) and set an SSL context; that is on the [roadmap](roadmap.md). Until then, use a long random device token per station and rotate it with `shireview rotate-token` if a station is lost or stolen.

## Backups

SQLite can be copied safely while running:

```bash
sqlite3 "$SHIREVIEW_DB" ".backup '/var/backups/shireview-$(date +%F).sqlite3'"
```

## Personal data

ShireView stores phone numbers of farmers and watchers, and readings tied to named sites. Follow Malawi's Data Protection Act 2024 (and GDPR when EU partners handle the data): collect consent, limit access to the dashboard, delete contacts who leave, and publish only anonymised data sets.
