# SPDX-License-Identifier: Apache-2.0
"""The station (C++) and the server (Python) must raise identical alerts."""

import math
import random
import shutil
import subprocess
from pathlib import Path

import pytest

from shirealert.rules import AlertEngine, EngineState

TEST_HOST = Path(__file__).resolve().parents[2] / "firmware" / "shirenode" / "test_host"


@pytest.fixture(scope="module")
def replay():
    if not shutil.which("make") or not shutil.which("g++"):
        pytest.skip("needs make and g++")
    subprocess.run(["make", "-s", "-C", str(TEST_HOST), "replay"], check=True)
    return TEST_HOST / "shire_replay"


def random_walk(seed: int, n: int = 400):
    rng = random.Random(seed)
    do, temp, ph, level, batt = 6.0, 27.0, 7.5, 100.0, 4.0
    t = 0
    rows = []
    for _ in range(n):
        t += rng.choice((300, 900, 900, 1800))
        do = min(14, max(0.5, do + rng.gauss(0, 0.6)))
        temp = min(36, max(16, temp + rng.gauss(0, 0.5)))
        ph = min(10.5, max(5.5, ph + rng.gauss(0, 0.15)))
        level = min(200, max(20, level + rng.gauss(0, 4)))
        batt = min(4.2, max(3.2, batt + rng.gauss(0, 0.03)))
        vals = [round(do, 2), round(temp, 2), round(ph, 2), round(level, 1), round(batt, 2)]
        r = rng.random()
        if r < 0.02:
            vals[1] = -999.0  # temperature probe fault
        elif r < 0.05:
            vals[3] = None  # level not measured this time
        rows.append((t, vals))
    return rows


def run_cpp(replay, rows, limits, mute):
    lines = [f"limit {k} {'nan' if v is None else v}" for k, v in limits.items()]
    if mute:
        lines.append(f"mute {mute}")
    for t, vals in rows:
        lines.append(f"{t} " + " ".join("nan" if v is None else str(v) for v in vals))
    out = subprocess.run([str(replay)], input="\n".join(lines) + "\n", capture_output=True, text=True, check=True)
    steps, cur = [], []
    for line in out.stdout.splitlines():
        if line == "--":
            steps.append(cur)
            cur = []
        else:
            typ, code, metric, value = line.split()
            cur.append((typ, None if code == "-" else code, metric, round(float(value), 3)))
    return steps


def run_py(rows, limits, mute):
    engine = AlertEngine(limits)
    state = EngineState()
    state.muted_until_s = mute
    keys = ("do_mgl", "temp_c", "ph", "level_cm", "batt_v")
    steps = []
    for t, vals in rows:
        events = engine.evaluate(state, dict(zip(keys, vals, strict=True)), t)
        steps.append(
            [
                (
                    e.type,
                    e.code,
                    e.metric,
                    round(e.value, 3) if e.value is not None and math.isfinite(e.value) else e.value,
                )
                for e in events
            ]
        )
    return steps


@pytest.mark.parametrize("seed", range(12))
def test_random_sequences_match(replay, seed):
    rows = random_walk(seed)
    limits = {"LEVEL_LOW": 60.0, "LEVEL_HIGH": 160.0} if seed % 2 else {}
    mute = 20000 if seed % 3 == 0 else 0
    cpp = run_cpp(replay, rows, limits, mute)
    py = run_py(rows, limits, mute)
    assert len(cpp) == len(py)
    for i, (a, b) in enumerate(zip(cpp, py, strict=True)):
        assert a == b, f"step {i} at t={rows[i][0]} values={rows[i][1]}"
    assert sum(len(s) for s in py) > 0  # the walk must actually exercise the rules
