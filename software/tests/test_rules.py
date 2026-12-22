# SPDX-License-Identifier: Apache-2.0
"""Same scenarios as firmware/shirenode/test_host/test_rules.cpp."""

from shirealert.rules import CLEARED, FAULT, RAISED, REPEAT, AlertEngine, EngineState


def feed(engine, state, now, do, temp=27.0, ph=7.5):
    return engine.evaluate(state, {"do_mgl": do, "temp_c": temp, "ph": ph, "batt_v": 4.0}, now)


def setup():
    return AlertEngine(), EngineState()


def test_critical_oxygen_needs_two_readings():
    e, s = setup()
    assert feed(e, s, 0, 2.5) == []  # one low reading could be a probe glitch
    ev = feed(e, s, 300, 2.5)
    assert [(x.type, x.code) for x in ev] == [(RAISED, "DO_CRIT")]
    assert ev[0].severity == "critical"


def test_low_oxygen_needs_two_readings():
    e, s = setup()
    assert feed(e, s, 0, 3.8) == []
    assert [x.code for x in feed(e, s, 900, 3.7)] == ["DO_LOW"]


def test_downgrade_then_clear():
    e, s = setup()
    feed(e, s, 0, 2.5)
    feed(e, s, 300, 2.6)
    assert [(x.type, x.code) for x in feed(e, s, 600, 3.6)] == [(RAISED, "DO_LOW")]
    assert feed(e, s, 900, 4.2) == []
    assert [(x.type, x.code) for x in feed(e, s, 1200, 4.6)] == [(CLEARED, "DO_LOW")]


def test_repeat_every_30_minutes_while_critical():
    e, s = setup()
    feed(e, s, 0, 2.5)
    assert [x.code for x in feed(e, s, 300, 2.4)] == ["DO_CRIT"]
    assert feed(e, s, 600, 2.4) == []
    assert [(x.type, x.code) for x in feed(e, s, 2100, 2.3)] == [(REPEAT, "DO_CRIT")]


def test_pause_keeps_critical_alerts():
    e, s = setup()
    s.muted_until_s = 7200
    feed(e, s, 0, 3.8)
    assert feed(e, s, 10, 3.8) == []
    assert feed(e, s, 300, 2.0) == []
    assert [x.code for x in feed(e, s, 600, 2.0)] == ["DO_CRIT"]


def test_fault_once_and_site_limits():
    e, s = setup()
    ev = feed(e, s, 0, 6.0, temp=-999.0)
    assert [(x.type, x.metric) for x in ev] == [(FAULT, "temp_c")]
    assert feed(e, s, 900, 6.0, temp=-999.0) == []
    level = AlertEngine({"LEVEL_LOW": 60})
    st = EngineState()
    for t in range(2):
        assert level.evaluate(st, {"level_cm": 50}, t) == []
    assert [x.code for x in level.evaluate(st, {"level_cm": 50}, 3)] == ["LEVEL_LOW"]


def test_state_round_trip():
    e, s = setup()
    feed(e, s, 0, 2.5)
    feed(e, s, 300, 2.5)
    s2 = EngineState.from_dict(s.to_dict())
    assert s2.active_codes() == ["DO_CRIT", "DO_LOW"]
    assert feed(e, s2, 2100, 2.5)[0].type == REPEAT
