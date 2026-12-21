#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Pretend to be a ShireNode: post realistic readings to a ShireView server.

Useful for demos, the ShireEye Challenge hackathon, and testing alert set-ups
without a station in the water. A fish pond's oxygen swings over the day:
high in the afternoon (algae make oxygen), lowest before dawn. Add --crash to
simulate a night-time oxygen crash.

  python3 tools/simulate_node.py --url http://127.0.0.1:8080 --device SE-N1-0007 --token <token> --hours 48
"""

from __future__ import annotations

import argparse
import math
import random
import sys
import time

import httpx


def pond_day(hour: float, rng: random.Random, crash: bool) -> dict[str, float]:
    # Oxygen peaks about 16:00 and bottoms out about 05:00.
    do = 6.5 + 2.5 * math.sin((hour - 10) / 24 * 2 * math.pi) + rng.gauss(0, 0.2)
    if crash and 1 <= hour % 24 <= 6:
        do -= 3.5  # cloudy day + heavy feeding: night-time crash
    temp = 27.0 + 2.0 * math.sin((hour - 9) / 24 * 2 * math.pi) + rng.gauss(0, 0.1)
    ph = 7.6 + 0.6 * math.sin((hour - 10) / 24 * 2 * math.pi) + rng.gauss(0, 0.05)
    return {
        "do_mgl": round(max(0.2, do), 2),
        "temp_c": round(temp, 2),
        "ph": round(ph, 2),
    }


def main() -> int:
    p = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    p.add_argument("--url", default="http://127.0.0.1:8080")
    p.add_argument("--device", required=True)
    p.add_argument("--token", required=True)
    p.add_argument(
        "--hours", type=float, default=24, help="history to generate, ending now"
    )
    p.add_argument("--interval-min", type=int, default=15)
    p.add_argument("--crash", action="store_true", help="add a night-time oxygen crash")
    p.add_argument("--seed", type=int, default=1)
    args = p.parse_args()

    rng = random.Random(args.seed)
    now = int(time.time())
    start = now - int(args.hours * 3600)
    readings = []
    for i, ts in enumerate(range(start, now, args.interval_min * 60), start=1):
        hour = (ts % 86400) / 3600 + 2  # Malawi is UTC+2
        values = pond_day(hour, rng, args.crash)
        readings.append(
            {
                "seq": i,
                "ts": ts,
                **values,
                "level_cm": None,
                "batt_v": round(3.9 + rng.gauss(0, 0.02), 2),
                "rssi": -80 + rng.randint(-6, 6),
                "alerts": [],
                "faults": 0,
            }
        )
    sent = 0
    with httpx.Client(
        base_url=args.url, headers={"Authorization": f"Bearer {args.token}"}, timeout=30
    ) as client:
        for k in range(0, len(readings), 16):  # same batch size as the firmware
            body = {
                "v": 1,
                "device": args.device,
                "fw": "sim",
                "readings": readings[k : k + 16],
            }
            r = client.post("/api/v1/readings", json=body)
            if r.status_code != 200:
                print(f"HTTP {r.status_code}: {r.text}", file=sys.stderr)
                return 1
            sent += r.json()["accepted"]
            if r.json()["alerts"]:
                print("alerts:", ", ".join(r.json()["alerts"]))
    print(f"sent {sent} readings to {args.url}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
