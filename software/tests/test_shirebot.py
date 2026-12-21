# SPDX-License-Identifier: Apache-2.0
import pytest

from shirebot.cli import main as shirebot_main
from shirebot.control import StickMapping, deadzone, expo
from shirebot.inspection import Finding, InspectionSession
from shirebot.report import render_csv, render_html
from shirebot.vehicle import SimVehicle
from shirebot.video import record_pipeline, snapshot_name, view_pipeline


def test_deadzone_and_expo():
    assert deadzone(0.05, 0.08) == 0.0
    assert deadzone(1.0, 0.08) == 1.0
    assert deadzone(-1.5, 0.08) == -1.0
    assert expo(1.0, 0.35) == pytest.approx(1.0)
    assert abs(expo(0.5, 0.35)) < 0.5


def test_sticks_to_ardusub_ranges():
    m = StickMapping(gain_index=3)
    centre = m.to_manual_control([0, 0, 0, 0, 0])
    assert centre.as_tuple() == (0, 0, 500, 0, 0)
    full = m.to_manual_control([1.0, -1.0, 0, 1.0, -1.0])  # yaw right, surge forward, sway right, rise
    assert (full.x, full.y, full.z, full.r) == (1000, 1000, 1000, 1000)
    m.gain_down()
    half = m.to_manual_control([0, -1.0, 0, 0, 0])
    assert half.x == 750


def test_simulator_dives_and_turns():
    v = SimVehicle()
    m = StickMapping(gain_index=3)
    v.send(m.to_manual_control([0, 0, 0, 0, 1.0]))  # dive, not armed yet
    v.step(5)
    assert v.telemetry().depth_m == 0.0
    v.arm()
    for _ in range(50):
        v.step(0.1)
    assert v.telemetry().depth_m == pytest.approx(2.0, abs=0.05)
    v.send(m.to_manual_control([1.0, 0, 0, 0, 0]))
    v.step(1.0)
    assert v.telemetry().heading_deg == pytest.approx(60.0, abs=0.5)
    v.set_mode("ALT_HOLD")
    assert v.telemetry().mode == "ALT_HOLD"


def test_inspection_round_trip_and_report(tmp_path):
    s = InspectionSession(site="Lakeside", cage="C3", operator="Chikondi")
    s.add(Finding("hole", "high", depth_m=3.2, heading_deg=90, note="north corner, 10 cm"))
    s.add(Finding("dead_fish", "medium", depth_m=5.0, count=4))
    s.add(Finding("fouling", "low", depth_m=1.0))
    s.finish()
    path = s.save(tmp_path / "c3.jsonl")
    back = InspectionSession.load(path)
    assert back.summary() == {"hole": 1, "dead_fish": 1, "fouling": 1}
    assert back.dead_fish() == 4
    assert back.max_depth_m == 5.0
    assert len(back.needs_action()) == 1
    html = render_html(back)
    assert "Act today" in html and "north corner, 10 cm" in html and "Dead fish counted: 4" in html
    assert render_csv(back).count("\n") == 4
    with pytest.raises(ValueError):
        Finding("kraken")


def test_video_helpers():
    assert "udpsrc port=5600" in view_pipeline()
    assert "filesink location=dive.mp4" in record_pipeline("dive.mp4")
    assert snapshot_name("Lakeside Cages", "C3", 0).startswith("Lakeside-Cages-C3-")


def test_inspect_cli_offline(tmp_path, monkeypatch, capsys):
    answers = iter(["h high hole by the door", "d 3", "zzz", "q"])
    monkeypatch.setattr("builtins.input", lambda _prompt="": next(answers))
    out = tmp_path / "log.jsonl"
    assert (
        shirebot_main(
            ["inspect", "--offline", "--site", "Lakeside", "--cage", "C1", "--operator", "Chikondi", "--out", str(out)]
        )
        == 0
    )
    s = InspectionSession.load(out)
    assert s.summary() == {"hole": 1, "dead_fish": 1}
    assert out.with_suffix(".html").exists()
    assert "unknown finding" in capsys.readouterr().out
    assert shirebot_main(["report", str(out), "--csv", str(tmp_path / "log.csv")]) == 0
