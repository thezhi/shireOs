# SPDX-License-Identifier: Apache-2.0
"""Load the shared ShireAlert specification."""

from __future__ import annotations

import json
from dataclasses import dataclass
from functools import lru_cache
from importlib import resources
from typing import Any

SEVERITIES = ("warning", "critical")


@dataclass(frozen=True)
class Metric:
    key: str
    label_en: str
    label_ny: str
    unit: str
    min: float
    max: float
    decimals: int

    def label(self, lang: str) -> str:
        return self.label_ny if lang == "ny" else self.label_en

    def in_range(self, value: float | None) -> bool:
        return value is not None and self.min <= value <= self.max


@dataclass(frozen=True)
class Rule:
    code: str
    metric: str
    op: str  # "lt" or "gt"
    threshold: float | None  # None = off until set for the site
    hysteresis: float
    confirm: int
    severity: str
    repeat_minutes: int
    supersedes: str | None

    def breaches(self, threshold: float, value: float) -> bool:
        return value < threshold if self.op == "lt" else value > threshold

    def recovered(self, threshold: float, value: float) -> bool:
        if self.op == "lt":
            return value >= threshold + self.hysteresis
        return value <= threshold - self.hysteresis


def _read_json(name: str) -> dict[str, Any]:
    text = resources.files("shirealert").joinpath("spec", name).read_text(encoding="utf-8")
    return json.loads(text)


@lru_cache(maxsize=1)
def load_rules() -> tuple[dict[str, Metric], tuple[Rule, ...]]:
    data = _read_json("alert_rules.json")
    metrics = {
        key: Metric(
            key=key,
            label_en=m["label_en"],
            label_ny=m["label_ny"],
            unit=m["unit"],
            min=float(m["min"]),
            max=float(m["max"]),
            decimals=int(m["decimals"]),
        )
        for key, m in data["metrics"].items()
    }
    rules = tuple(
        Rule(
            code=r["code"],
            metric=r["metric"],
            op=r["op"],
            threshold=None if r["threshold"] is None else float(r["threshold"]),
            hysteresis=float(r["hysteresis"]),
            confirm=int(r["confirm"]),
            severity=r["severity"],
            repeat_minutes=int(r["repeat_minutes"]),
            supersedes=r.get("supersedes"),
        )
        for r in data["rules"]
    )
    return metrics, rules


@lru_cache(maxsize=1)
def load_messages() -> dict[str, dict[str, str]]:
    return _read_json("messages.json")["languages"]


METRICS, RULES = load_rules()
RULES_BY_CODE = {r.code: r for r in RULES}
LANGUAGES = tuple(load_messages().keys())


def default_limits() -> dict[str, float | None]:
    return {r.code: r.threshold for r in RULES}
