# SPDX-License-Identifier: Apache-2.0
"""Joystick to ArduSub MANUAL_CONTROL mapping.

ArduSub expects x (forward), y (right), r (yaw right) in -1000..1000 and
z (up) in 0..1000 with 500 meaning "hold depth / no vertical thrust".
"""

from __future__ import annotations

from dataclasses import dataclass, field

GAINS = (0.25, 0.5, 0.75, 1.0)


def deadzone(v: float, dz: float) -> float:
    """Zero small stick movements and rescale the rest to keep full range."""
    v = max(-1.0, min(1.0, v))
    if abs(v) <= dz:
        return 0.0
    sign = 1.0 if v > 0 else -1.0
    return sign * (abs(v) - dz) / (1.0 - dz)


def expo(v: float, amount: float) -> float:
    """Soften the centre of the stick for fine control (0 = linear, 1 = cubic)."""
    return (1.0 - amount) * v + amount * v * v * v


@dataclass
class ManualControl:
    x: int = 0
    y: int = 0
    z: int = 500
    r: int = 0
    buttons: int = 0

    def as_tuple(self) -> tuple[int, int, int, int, int]:
        return self.x, self.y, self.z, self.r, self.buttons


@dataclass
class StickMapping:
    """Which joystick axes drive which motion, for a standard gamepad."""

    surge_axis: int = 1  # left stick up/down: forward/back
    yaw_axis: int = 0  # left stick left/right: turn
    heave_axis: int = 4  # right stick up/down: up/down
    sway_axis: int = 3  # right stick left/right: sideways
    invert_surge: bool = True  # pushing up gives -1 on most pads
    invert_heave: bool = True
    deadzone: float = 0.08
    expo: float = 0.35
    gain_index: int = 1
    gains: tuple[float, ...] = field(default=GAINS)

    @property
    def gain(self) -> float:
        return self.gains[self.gain_index]

    def gain_up(self) -> float:
        self.gain_index = min(self.gain_index + 1, len(self.gains) - 1)
        return self.gain

    def gain_down(self) -> float:
        self.gain_index = max(self.gain_index - 1, 0)
        return self.gain

    def shape(self, v: float) -> float:
        return expo(deadzone(v, self.deadzone), self.expo) * self.gain

    def to_manual_control(self, axes: list[float], buttons: int = 0) -> ManualControl:
        def axis(i: int, invert: bool = False) -> float:
            v = axes[i] if i < len(axes) else 0.0
            return -v if invert else v

        surge = self.shape(axis(self.surge_axis, self.invert_surge))
        sway = self.shape(axis(self.sway_axis))
        heave = self.shape(axis(self.heave_axis, self.invert_heave))
        yaw = self.shape(axis(self.yaw_axis))
        return ManualControl(
            x=round(surge * 1000),
            y=round(sway * 1000),
            z=round(500 + heave * 500),
            r=round(yaw * 1000),
            buttons=buttons,
        )
