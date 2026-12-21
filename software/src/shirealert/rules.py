# SPDX-License-Identifier: Apache-2.0
"""ShireAlert rule engine.

This is a line-by-line port of firmware/shirenode/lib/shirecore/src/rules.cpp.
Numbers are rounded to 32-bit floats like on the ESP32, so the station and the
server raise exactly the same alerts (checked by tests/test_parity.py).
"""

from __future__ import annotations

import struct
from collections.abc import Mapping
from dataclasses import asdict, dataclass, field

from .spec import METRICS, RULES, RULES_BY_CODE, default_limits

RAISED = "raised"
REPEAT = "repeat"
CLEARED = "cleared"
FAULT = "fault"

_T_NONE, _T_RAISED, _T_CLEARED, _T_HELD = range(4)


def f32(x: float) -> float:
    """Round to the nearest 32-bit float, as the firmware stores numbers."""
    return struct.unpack("<f", struct.pack("<f", x))[0]


@dataclass
class AlertState:
    streak: int = 0
    active: bool = False
    raised_s: int = 0
    last_sent_s: int = 0


@dataclass
class EngineState:
    alerts: dict[str, AlertState] = field(default_factory=lambda: {r.code: AlertState() for r in RULES})
    faults: set[str] = field(default_factory=set)
    muted_until_s: int = 0

    def active_codes(self) -> list[str]:
        return [r.code for r in RULES if self.alerts[r.code].active]

    def to_dict(self) -> dict:
        return {
            "alerts": {code: asdict(st) for code, st in self.alerts.items()},
            "faults": sorted(self.faults),
            "muted_until_s": self.muted_until_s,
        }

    @classmethod
    def from_dict(cls, data: Mapping | None) -> EngineState:
        state = cls()
        if not data:
            return state
        for code, st in data.get("alerts", {}).items():
            if code in state.alerts:
                state.alerts[code] = AlertState(**st)
        state.faults = set(data.get("faults", []))
        state.muted_until_s = int(data.get("muted_until_s", 0))
        return state


@dataclass(frozen=True)
class Event:
    type: str
    code: str | None  # None for sensor faults
    metric: str
    value: float | None
    severity: str


class AlertEngine:
    """Evaluate readings against site limits (None switches a rule off)."""

    def __init__(self, limits: Mapping[str, float | None] | None = None):
        merged = default_limits()
        if limits:
            unknown = set(limits) - set(merged)
            if unknown:
                raise ValueError(f"unknown alert codes: {sorted(unknown)}")
            merged.update(limits)
        self.limits = {code: (None if v is None else f32(float(v))) for code, v in merged.items()}
        self._muted_by: dict[str, str] = {}
        for rule in RULES:
            if rule.supersedes:
                self._muted_by[rule.supersedes] = rule.code

    def evaluate(self, state: EngineState, values: Mapping[str, float | None], now_s: int) -> list[Event]:
        events: list[Event] = []
        muted = now_s < state.muted_until_s
        v32 = {k: (None if values.get(k) is None else f32(float(values[k]))) for k in METRICS}

        # Sensor faults: a value is present but physically impossible.
        faulted: set[str] = set()
        for key, metric in METRICS.items():
            v = v32[key]
            if v is None:
                continue
            if not (f32(metric.min) <= v <= f32(metric.max)):
                faulted.add(key)
                if key not in state.faults:
                    state.faults.add(key)
                    if not muted:
                        events.append(Event(FAULT, None, key, v, "warning"))
            else:
                state.faults.discard(key)

        # Pass 1: update every rule's state.
        tr: dict[str, int] = {}
        for rule in RULES:
            tr[rule.code] = _T_NONE
            st = state.alerts[rule.code]
            threshold = self.limits[rule.code]
            v = v32[rule.metric]
            if threshold is None:
                st.active = False
                st.streak = 0
                continue
            if v is None or rule.metric in faulted:
                continue
            if not st.active:
                if rule.breaches(threshold, v):
                    st.streak = min(st.streak + 1, 255)
                    if st.streak >= rule.confirm:
                        st.active = True
                        st.raised_s = now_s
                        tr[rule.code] = _T_RAISED
                else:
                    st.streak = 0
            elif self._recovered(rule.code, threshold, v):
                st.active = False
                st.streak = 0
                tr[rule.code] = _T_CLEARED
            else:
                tr[rule.code] = _T_HELD

        # Pass 2: decide which messages to send.
        for rule in RULES:
            t = tr[rule.code]
            if t == _T_NONE:
                continue
            st = state.alerts[rule.code]
            v = v32[rule.metric]
            boss = self._muted_by.get(rule.code)
            suppressed = boss is not None and state.alerts[boss].active
            quiet = muted and rule.severity != "critical"

            if t == _T_RAISED:
                st.last_sent_s = now_s
                if not suppressed and not quiet:
                    events.append(Event(RAISED, rule.code, rule.metric, v, rule.severity))
            elif t == _T_CLEARED:
                boss_cleared_now = boss is not None and tr[boss] == _T_CLEARED
                if suppressed or boss_cleared_now:
                    continue
                lower = rule.supersedes
                if lower and state.alerts[lower].active:
                    low_rule = RULES_BY_CODE[lower]
                    state.alerts[lower].last_sent_s = now_s
                    if not (muted and low_rule.severity != "critical"):
                        events.append(Event(RAISED, lower, low_rule.metric, v, low_rule.severity))
                elif not quiet:
                    events.append(Event(CLEARED, rule.code, rule.metric, v, rule.severity))
            else:  # held
                if suppressed:
                    continue
                repeat_s = rule.repeat_minutes * 60
                if repeat_s > 0 and now_s - st.last_sent_s >= repeat_s and not quiet:
                    st.last_sent_s = now_s
                    events.append(Event(REPEAT, rule.code, rule.metric, v, rule.severity))
        return events

    def _recovered(self, code: str, threshold: float, v: float) -> bool:
        rule = RULES_BY_CODE[code]
        bound = f32(threshold + f32(rule.hysteresis)) if rule.op == "lt" else f32(threshold - f32(rule.hysteresis))
        return v >= bound if rule.op == "lt" else v <= bound
