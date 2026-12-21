# SPDX-License-Identifier: Apache-2.0
"""shirealert command line: preview messages and send a test SMS."""

from __future__ import annotations

import argparse
import sys

from .gateways import gateway_from_env
from .messages import format_offline, format_online, format_template, is_gsm7, sms_length
from .spec import LANGUAGES, RULES, load_messages


def preview(lang: str, site: str) -> int:
    table = load_messages()[lang]
    worst = 0
    for key, template in table.items():
        rule = next((r for r in RULES if r.code == key), None)
        metric = rule.metric if rule else "do_mgl"
        if key == "OFFLINE":
            text = format_offline(site, 3, lang)
        elif key == "ONLINE":
            text = format_online(site, lang)
        else:
            text = format_template(template, site, metric, 12.34, lang)
        n = sms_length(text)
        worst = max(worst, n)
        flag = "" if is_gsm7(text) and n <= 160 else "  <-- check"
        print(f"{key:13} {n:3}  {text}{flag}")
    print(f"\nlongest: {worst} of 160 characters")
    return 0 if worst <= 160 else 1


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="shirealert", description=__doc__)
    sub = parser.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("preview", help="print every SMS template with sample values")
    p.add_argument("--lang", choices=LANGUAGES, default="en")
    p.add_argument("--site", default="Nsanje Cluster 2")
    s = sub.add_parser("send-test", help="send one test SMS through the configured gateway")
    s.add_argument("--to", required=True, help="phone number in +265 format")
    s.add_argument("--message", default="ShireAlert test: this phone will receive ShireEye alerts.")
    args = parser.parse_args(argv)
    if args.cmd == "preview":
        return preview(args.lang, args.site)
    gateway = gateway_from_env()
    ok = gateway.send(args.to, args.message)
    print(f"{gateway.name}: {'sent' if ok else 'FAILED'}")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
