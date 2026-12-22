# SPDX-License-Identifier: Apache-2.0
"""shireview command line: set up sites, stations and contacts, and run the server.

Examples:
  shireview init
  shireview add-site --slug nsanje-c2 --name "Nsanje Cluster 2" --district Nsanje --kind pond
  shireview add-device --id SE-N1-0007 --site nsanje-c2
  shireview add-contact --site nsanje-c2 --phone 0888000111 --role watcher --lang en --name "Extension officer"
  shireview remove-contact --site nsanje-c2 --phone 0888000111
  shireview set-limit --site nsanje-c2 --code LEVEL_LOW --value 60
  SHIREVIEW_ADMIN_PASSWORD=... shireview serve --port 8080
"""

from __future__ import annotations

import argparse
import os
import sys

from shirealert.spec import LANGUAGES, RULES_BY_CODE

from .db import ROLES, SITE_KINDS, Database


def _db(args) -> Database:
    db = Database(args.db)
    db.init()
    return db


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        prog="shireview", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument(
        "--db",
        default=os.environ.get("SHIREVIEW_DB", "shireview.sqlite3"),
        help="SQLite file (default: $SHIREVIEW_DB or shireview.sqlite3)",
    )
    sub = parser.add_subparsers(dest="cmd", required=True)

    sub.add_parser("init", help="create the database")

    p = sub.add_parser("add-site", help="add a farm, cage group or hatchery")
    p.add_argument("--slug", required=True, help="short id used in links, e.g. nsanje-c2")
    p.add_argument("--name", required=True, help="name used in SMS, at most 20 characters")
    p.add_argument("--district", default="")
    p.add_argument("--kind", choices=SITE_KINDS, default="pond")
    p.add_argument("--offline-hours", type=int, default=3, help="alert watchers after this long without data")
    p.add_argument("--sms-farmers", action="store_true", help="ShireView also texts farmers (station has no SMS)")

    p = sub.add_parser("add-device", help="register a ShireNode and print its token")
    p.add_argument("--id", required=True, help="station id, e.g. SE-N1-0007")
    p.add_argument("--site", required=True)

    p = sub.add_parser("rotate-token", help="issue a new token for a ShireNode")
    p.add_argument("--id", required=True)

    p = sub.add_parser("add-contact", help="add someone who receives alerts")
    p.add_argument("--site", required=True)
    p.add_argument("--phone", required=True)
    p.add_argument("--lang", choices=LANGUAGES, default="en")
    p.add_argument("--role", choices=ROLES, default="watcher")
    p.add_argument("--name", default="")

    p = sub.add_parser("remove-contact", help="delete a phone number from a site (on request or at handover)")
    p.add_argument("--site", required=True)
    p.add_argument("--phone", required=True)

    p = sub.add_parser("set-limit", help="change an alert limit for a site")
    p.add_argument("--site", required=True)
    p.add_argument("--code", required=True, choices=sorted(RULES_BY_CODE))
    p.add_argument("--value", required=True, help="number, or 'off'")

    sub.add_parser("list", help="list sites")
    sub.add_parser("check-offline", help="alert watchers about silent stations (for cron)")

    p = sub.add_parser("serve", help="run the web server")
    p.add_argument("--host", default="127.0.0.1")
    p.add_argument("--port", type=int, default=8080)

    args = parser.parse_args(argv)
    try:
        return _run(args)
    except ValueError as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 2


def _run(args) -> int:
    if args.cmd == "init":
        _db(args)
        print(f"database ready: {args.db}")
    elif args.cmd == "add-site":
        site = _db(args).add_site(args.slug, args.name, args.district, args.kind, args.offline_hours, args.sms_farmers)
        print(f"added site {site.slug} ({site.name})")
    elif args.cmd == "add-device":
        token = _db(args).add_device(args.id, args.site)
        print(f"registered {args.id}. Put this token in the station's node_settings.h (shown only once):\n{token}")
    elif args.cmd == "rotate-token":
        print(_db(args).rotate_token(args.id))
    elif args.cmd == "add-contact":
        _db(args).add_contact(args.site, args.phone, args.lang, args.role, args.name)
        print("contact saved")
    elif args.cmd == "remove-contact":
        removed = _db(args).remove_contact(args.site, args.phone)
        print("contact removed" if removed else "no such contact")
    elif args.cmd == "set-limit":
        value = None if args.value.lower() == "off" else float(args.value)
        _db(args).set_limit(args.site, args.code, value)
        print(f"{args.code} for {args.site}: {'off' if value is None else value}")
    elif args.cmd == "list":
        for s in _db(args).sites():
            print(f"{s.slug:20} {s.name:20} {s.district:12} {s.kind}")
    elif args.cmd == "check-offline":
        from shirealert.gateways import gateway_from_env

        from .service import AlertService

        flagged = AlertService(_db(args), gateway_from_env()).check_offline()
        print("offline: " + (", ".join(flagged) if flagged else "none"))
    elif args.cmd == "serve":
        import uvicorn

        from .app import create_app

        uvicorn.run(create_app(args.db), host=args.host, port=args.port)
    return 0


if __name__ == "__main__":
    sys.exit(main())
