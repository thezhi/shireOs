# Security policy

## Reporting a vulnerability

Please **do not** open a public issue. Use GitHub's private reporting instead: **Security → Report a vulnerability** on this repository. We aim to reply within 7 days.

## What to protect

* **Device tokens.** Each ShireNode has its own token; ShireView stores only a hash. If a station is lost, rotate its token with `shireview rotate-token --id <device>`.
* **Phone numbers** of farmers and watchers are personal data. Never put real numbers in issues, tests or commits.
* **SMS commands** are accepted only from numbers on a station's contact list. Admin commands need an admin number.
* **The dashboard** must run behind HTTPS with a strong `SHIREVIEW_ADMIN_PASSWORD`.

## Known limits

* The SIM7600 encrypts uploads but does not verify the server certificate by default. Certificate checking is on the roadmap.
* SMS sender numbers can be spoofed on some networks. Keep the admin list short, and check the station's SMS replies for commands you did not send.
