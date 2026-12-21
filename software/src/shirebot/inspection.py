# SPDX-License-Identifier: Apache-2.0
"""Inspection log for ShireBot dives: what was found on which cage, where."""

from __future__ import annotations

import json
import time
from dataclasses import asdict, dataclass, field
from pathlib import Path

FINDING_KINDS = {
    "hole": "Hole in the net",
    "tear": "Torn or weak netting",
    "fouling": "Fouling (algae, weed, mussels) blocking water flow",
    "dead_fish": "Dead fish on the net floor",
    "sick_fish": "Fish looking sick (spots, wounds, odd swimming)",
    "predator": "Predator or predator damage (otter, crocodile, bird)",
    "mooring": "Mooring, rope or frame damage",
    "other": "Other",
}
SEVERITIES = ("low", "medium", "high")


@dataclass
class Finding:
    kind: str
    severity: str = "medium"
    depth_m: float | None = None
    heading_deg: float | None = None
    count: int | None = None  # e.g. number of dead fish
    note: str = ""
    snapshot: str | None = None  # image file name
    ts: float = field(default_factory=time.time)

    def __post_init__(self) -> None:
        if self.kind not in FINDING_KINDS:
            raise ValueError(f"kind must be one of {sorted(FINDING_KINDS)}")
        if self.severity not in SEVERITIES:
            raise ValueError(f"severity must be one of {SEVERITIES}")


@dataclass
class InspectionSession:
    site: str
    cage: str
    operator: str
    started: float = field(default_factory=time.time)
    ended: float | None = None
    max_depth_m: float = 0.0
    findings: list[Finding] = field(default_factory=list)

    def add(self, finding: Finding) -> Finding:
        self.findings.append(finding)
        if finding.depth_m is not None:
            self.max_depth_m = max(self.max_depth_m, finding.depth_m)
        return finding

    def note_depth(self, depth_m: float) -> None:
        self.max_depth_m = max(self.max_depth_m, depth_m)

    def finish(self) -> None:
        self.ended = time.time()

    @property
    def duration_min(self) -> float:
        end = self.ended if self.ended is not None else time.time()
        return (end - self.started) / 60.0

    def summary(self) -> dict[str, int]:
        counts: dict[str, int] = {}
        for f in self.findings:
            counts[f.kind] = counts.get(f.kind, 0) + 1
        return counts

    def dead_fish(self) -> int:
        return sum(f.count or 1 for f in self.findings if f.kind == "dead_fish")

    def needs_action(self) -> list[Finding]:
        """Findings that need the farmer to act today."""
        return [f for f in self.findings if f.severity == "high" or f.kind in ("hole", "predator")]

    # --- storage: one JSON object per line, easy to append during a dive ---
    def save(self, path: str | Path) -> Path:
        path = Path(path)
        header = {k: v for k, v in asdict(self).items() if k != "findings"}
        lines = [json.dumps({"session": header})]
        lines += [json.dumps({"finding": asdict(f)}) for f in self.findings]
        path.write_text("\n".join(lines) + "\n", encoding="utf-8")
        return path

    @classmethod
    def load(cls, path: str | Path) -> InspectionSession:
        session = None
        for line in Path(path).read_text(encoding="utf-8").splitlines():
            if not line.strip():
                continue
            item = json.loads(line)
            if "session" in item:
                session = cls(**item["session"])
            elif "finding" in item:
                if session is None:
                    raise ValueError("finding before session header")
                session.findings.append(Finding(**item["finding"]))
        if session is None:
            raise ValueError(f"{path}: no session header")
        return session
