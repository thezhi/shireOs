# SPDX-License-Identifier: Apache-2.0
"""shirebot command line.

shirebot drive --sim                      practise with the simulator and a gamepad
shirebot drive --connection udpin:0.0.0.0:14550
shirebot inspect --site "Lakeside" --cage C3 --operator Chikondi [--connection ...]
shirebot report C3.jsonl --html C3.html --csv C3.csv
shirebot video --record dive.mp4
"""

from __future__ import annotations

import argparse
import sys
import time
from pathlib import Path

from .control import StickMapping
from .inspection import FINDING_KINDS, SEVERITIES, Finding, InspectionSession
from .report import render_csv, render_html
from .vehicle import MavlinkVehicle, SimVehicle
from .video import record_pipeline, snapshot_name, view_pipeline

# Gamepad buttons (Xbox layout as seen by pygame).
BTN_A, BTN_B, BTN_X, BTN_Y, BTN_LB, BTN_RB = 0, 1, 2, 3, 4, 5

SHORTCUTS = {
    "h": "hole",
    "t": "tear",
    "f": "fouling",
    "d": "dead_fish",
    "s": "sick_fish",
    "p": "predator",
    "m": "mooring",
    "o": "other",
}


def _vehicle(args):
    return SimVehicle() if args.sim else MavlinkVehicle(args.connection)


def drive(args) -> int:
    try:
        import pygame
    except ImportError:
        print("Driving needs pygame: pip install 'shireos[joystick]'", file=sys.stderr)
        return 1
    pygame.init()
    pygame.joystick.init()
    if pygame.joystick.get_count() == 0:
        print("No gamepad found. Plug one in and try again.", file=sys.stderr)
        return 1
    pad = pygame.joystick.Joystick(args.joystick)
    pad.init()
    vehicle = _vehicle(args)
    mapping = StickMapping()
    print(f"ShireBot: {pad.get_name()} ready. A arm, B disarm, X manual, Y depth hold, LB/RB gain. Ctrl+C stops.")
    period = 1.0 / 20
    try:
        while True:
            for event in pygame.event.get():
                if event.type == pygame.JOYBUTTONDOWN:
                    if event.button == BTN_A:
                        vehicle.arm()
                    elif event.button == BTN_B:
                        vehicle.disarm()
                    elif event.button == BTN_X:
                        vehicle.set_mode("MANUAL")
                    elif event.button == BTN_Y:
                        vehicle.set_mode("ALT_HOLD")
                    elif event.button == BTN_LB:
                        mapping.gain_down()
                    elif event.button == BTN_RB:
                        mapping.gain_up()
            axes = [pad.get_axis(i) for i in range(pad.get_numaxes())]
            vehicle.send(mapping.to_manual_control(axes))
            if isinstance(vehicle, SimVehicle):
                vehicle.step(period)
            t = vehicle.telemetry()
            print(
                f"\r{'ARMED ' if t.armed else 'safe  '}{t.mode:9} depth {t.depth_m:4.1f} m  heading "
                f"{t.heading_deg:5.1f}  gain {mapping.gain:.2f}  batt {t.battery_v or 0:4.1f} V",
                end="",
            )
            time.sleep(period)
    except KeyboardInterrupt:
        vehicle.disarm()
        print("\nstopped, ShireBot disarmed")
    finally:
        vehicle.close()
    return 0


def inspect(args) -> int:
    vehicle = None if args.offline else _vehicle(args)
    session = InspectionSession(site=args.site, cage=args.cage, operator=args.operator)
    out = Path(args.out or f"{args.site}-{args.cage}-{time.strftime('%Y%m%d-%H%M')}.jsonl".replace(" ", "_"))
    keys = ", ".join(f"{k}={v}" for k, v in SHORTCUTS.items())
    print(
        f"Logging cage {args.cage}. Type a letter, optional severity ({'/'.join(SEVERITIES)}), "
        f"optional count, then a note.\n  {keys}\n  e.g. 'h high hole near north corner', 'd 3', 'q' to finish"
    )
    while True:
        try:
            line = input("> ").strip()
        except EOFError:
            break
        if not line:
            continue
        if line.lower() in ("q", "quit", "exit"):
            break
        parts = line.split()
        kind = SHORTCUTS.get(parts[0].lower(), parts[0].lower())
        if kind not in FINDING_KINDS:
            print(f"  unknown finding '{parts[0]}'")
            continue
        rest = parts[1:]
        severity = "medium"
        count = None
        if rest and rest[0].lower() in SEVERITIES:
            severity = rest.pop(0).lower()
        if rest and rest[0].isdigit():
            count = int(rest.pop(0))
        depth = heading = None
        if vehicle is not None:
            if isinstance(vehicle, SimVehicle):
                vehicle.step(0.1)
            t = vehicle.telemetry()
            depth, heading = round(t.depth_m, 2), round(t.heading_deg, 1)
            session.note_depth(t.depth_m)
        f = session.add(
            Finding(
                kind=kind,
                severity=severity,
                depth_m=depth,
                heading_deg=heading,
                count=count,
                note=" ".join(rest),
                snapshot=snapshot_name(args.site, args.cage) if args.snapshots else None,
            )
        )
        session.save(out)
        print(f"  logged {FINDING_KINDS[f.kind].lower()} ({f.severity})")
    session.finish()
    session.save(out)
    html = out.with_suffix(".html")
    html.write_text(render_html(session), encoding="utf-8")
    print(f"saved {out} and {html}: {len(session.findings)} findings, {len(session.needs_action())} need action")
    if vehicle is not None:
        vehicle.close()
    return 0


def report(args) -> int:
    session = InspectionSession.load(args.session)
    if args.html:
        Path(args.html).write_text(render_html(session), encoding="utf-8")
    if args.csv:
        Path(args.csv).write_text(render_csv(session), encoding="utf-8")
    counts = session.summary()
    print(f"{session.site} cage {session.cage}: " + (", ".join(f"{k} {n}" for k, n in counts.items()) or "no findings"))
    return 0


def video(args) -> int:
    print(record_pipeline(args.record, args.port) if args.record else view_pipeline(args.port))
    print("\nRun with: gst-launch-1.0 -e <pipeline>")
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        prog="shirebot", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    sub = parser.add_subparsers(dest="cmd", required=True)

    def link(p):
        g = p.add_mutually_exclusive_group()
        g.add_argument("--sim", action="store_true", help="use the simulator")
        g.add_argument("--connection", default="udpin:0.0.0.0:14550", help="MAVLink connection string")

    p = sub.add_parser("drive", help="drive ShireBot with a gamepad")
    link(p)
    p.add_argument("--joystick", type=int, default=0)

    p = sub.add_parser("inspect", help="log findings during a cage inspection")
    link(p)
    p.add_argument("--offline", action="store_true", help="log without a vehicle connection")
    p.add_argument("--site", required=True)
    p.add_argument("--cage", required=True)
    p.add_argument("--operator", required=True)
    p.add_argument("--out")
    p.add_argument("--snapshots", action="store_true", help="name a snapshot file for each finding")

    p = sub.add_parser("report", help="make an HTML or CSV report from an inspection log")
    p.add_argument("session")
    p.add_argument("--html")
    p.add_argument("--csv")

    p = sub.add_parser("video", help="print the GStreamer pipeline for ShireCam")
    p.add_argument("--record", help="MP4 file to record to")
    p.add_argument("--port", type=int, default=5600)

    args = parser.parse_args(argv)
    return {"drive": drive, "inspect": inspect, "report": report, "video": video}[args.cmd](args)


if __name__ == "__main__":
    sys.exit(main())
