# SPDX-License-Identifier: Apache-2.0
"""ShireEye data protocol: what a ShireNode sends to ShireView (docs/protocol.md)."""

from __future__ import annotations

import re

from pydantic import BaseModel, ConfigDict, Field, field_validator

PROTOCOL_VERSION = 1
METRIC_KEYS = ("do_mgl", "temp_c", "ph", "level_cm", "batt_v")
DEVICE_ID_RE = re.compile(r"^[A-Za-z0-9._-]{3,32}$")
MAX_BATCH = 200


class ReadingIn(BaseModel):
    """One sample. Missing probes are null."""

    model_config = ConfigDict(extra="ignore")

    seq: int = Field(ge=0, le=2**32 - 1)
    ts: int = Field(default=0, ge=0, description="Unix seconds; 0 when the station has no clock yet")
    do_mgl: float | None = None
    temp_c: float | None = None
    ph: float | None = None
    level_cm: float | None = None
    batt_v: float | None = None
    rssi: int | None = None
    alerts: list[str] = Field(default_factory=list, max_length=20)
    faults: int = 0

    def values(self) -> dict[str, float | None]:
        return {k: getattr(self, k) for k in METRIC_KEYS}


class BatchIn(BaseModel):
    model_config = ConfigDict(extra="ignore")

    v: int = PROTOCOL_VERSION
    device: str
    fw: str = "unknown"
    readings: list[ReadingIn] = Field(min_length=1, max_length=MAX_BATCH)

    @field_validator("device")
    @classmethod
    def _device_id(cls, value: str) -> str:
        if not DEVICE_ID_RE.match(value):
            raise ValueError("device id may use letters, digits, '.', '_' and '-' only")
        return value

    @field_validator("v")
    @classmethod
    def _version(cls, value: int) -> int:
        if value != PROTOCOL_VERSION:
            raise ValueError(f"unsupported protocol version {value}")
        return value


__all__ = ["BatchIn", "ReadingIn", "METRIC_KEYS", "PROTOCOL_VERSION", "MAX_BATCH"]
