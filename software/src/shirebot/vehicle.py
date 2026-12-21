# SPDX-License-Identifier: Apache-2.0
"""Talk to ShireBot: a real ArduSub vehicle over MAVLink, or a simulator."""

from __future__ import annotations

import math
import time
from dataclasses import dataclass
from typing import Protocol

from .control import ManualControl

# ArduSub flight modes (custom_mode numbers).
ARDUSUB_MODES = {
    "STABILIZE": 0,
    "ACRO": 1,
    "ALT_HOLD": 2,  # "depth hold"
    "AUTO": 3,
    "GUIDED": 4,
    "CIRCLE": 7,
    "SURFACE": 9,
    "POSHOLD": 16,
    "MANUAL": 19,
}
MODE_NAMES = {v: k for k, v in ARDUSUB_MODES.items()}


@dataclass
class Telemetry:
    armed: bool = False
    mode: str = "UNKNOWN"
    depth_m: float = 0.0
    heading_deg: float = 0.0
    battery_v: float | None = None
    water_temp_c: float | None = None
    time_s: float = 0.0


class Vehicle(Protocol):
    def arm(self) -> None: ...
    def disarm(self) -> None: ...
    def set_mode(self, mode: str) -> None: ...
    def send(self, mc: ManualControl) -> None: ...
    def telemetry(self) -> Telemetry: ...
    def close(self) -> None: ...


class MavlinkVehicle:
    """ArduSub over pymavlink. Default topside link: udpin:0.0.0.0:14550."""

    def __init__(self, connection: str = "udpin:0.0.0.0:14550", heartbeat_timeout_s: float = 15.0):
        try:
            from pymavlink import mavutil
        except ImportError as exc:  # pragma: no cover - depends on optional extra
            raise RuntimeError("pymavlink is needed: pip install 'shireos[bot]'") from exc
        self._mavutil = mavutil
        self.master = mavutil.mavlink_connection(connection, source_system=255)
        if self.master.wait_heartbeat(timeout=heartbeat_timeout_s) is None:
            raise TimeoutError(f"no heartbeat from ShireBot on {connection}")
        self._t = Telemetry()

    def arm(self) -> None:
        self.master.arducopter_arm()

    def disarm(self) -> None:
        self.master.arducopter_disarm()

    def set_mode(self, mode: str) -> None:
        mode_id = ARDUSUB_MODES[mode.upper()]
        flag = self._mavutil.mavlink.MAV_MODE_FLAG_CUSTOM_MODE_ENABLED
        self.master.mav.set_mode_send(self.master.target_system, flag, mode_id)

    def send(self, mc: ManualControl) -> None:
        self.master.mav.manual_control_send(self.master.target_system, mc.x, mc.y, mc.z, mc.r, mc.buttons)

    def telemetry(self) -> Telemetry:
        while True:
            msg = self.master.recv_match(blocking=False)
            if msg is None:
                break
            kind = msg.get_type()
            if kind == "HEARTBEAT" and msg.get_srcComponent() == 1:
                self._t.armed = bool(msg.base_mode & self._mavutil.mavlink.MAV_MODE_FLAG_SAFETY_ARMED)
                self._t.mode = MODE_NAMES.get(msg.custom_mode, str(msg.custom_mode))
            elif kind == "VFR_HUD":
                self._t.depth_m = max(0.0, -float(msg.alt))
                self._t.heading_deg = float(msg.heading)
            elif kind == "SYS_STATUS" and msg.voltage_battery not in (0, 65535):
                self._t.battery_v = msg.voltage_battery / 1000.0
            elif kind == "SCALED_PRESSURE2":  # external depth sensor reports water temperature
                self._t.water_temp_c = msg.temperature / 100.0
        self._t.time_s = time.time()
        return self._t

    def close(self) -> None:
        self.master.close()


class SimVehicle:
    """A simple ShireBot simulator for training pilots and for tests."""

    MAX_SPEED = 0.8  # m/s forward at full stick
    MAX_HEAVE = 0.4  # m/s vertical
    MAX_YAW = 60.0  # deg/s

    def __init__(self, max_depth_m: float = 8.0, battery_v: float = 16.4):
        self.max_depth = max_depth_m
        self.t = Telemetry(mode="MANUAL", battery_v=battery_v, water_temp_c=26.5)
        self._last: ManualControl = ManualControl()
        self.x = 0.0
        self.y = 0.0

    def arm(self) -> None:
        self.t.armed = True

    def disarm(self) -> None:
        self.t.armed = False

    def set_mode(self, mode: str) -> None:
        if mode.upper() not in ARDUSUB_MODES:
            raise KeyError(mode)
        self.t.mode = mode.upper()

    def send(self, mc: ManualControl) -> None:
        self._last = mc

    def step(self, dt: float) -> Telemetry:
        mc = self._last if self.t.armed else ManualControl()
        heading = math.radians(self.t.heading_deg)
        fwd = mc.x / 1000 * self.MAX_SPEED
        side = mc.y / 1000 * self.MAX_SPEED
        self.x += (fwd * math.cos(heading) - side * math.sin(heading)) * dt
        self.y += (fwd * math.sin(heading) + side * math.cos(heading)) * dt
        climb = (mc.z - 500) / 500 * self.MAX_HEAVE
        if self.t.mode == "ALT_HOLD" and mc.z == 500:
            climb = 0.0
        self.t.depth_m = min(self.max_depth, max(0.0, self.t.depth_m - climb * dt))
        self.t.heading_deg = (self.t.heading_deg + mc.r / 1000 * self.MAX_YAW * dt) % 360.0
        if self.t.battery_v is not None and self.t.armed:
            self.t.battery_v = max(13.0, self.t.battery_v - 0.0004 * dt * (abs(mc.x) + abs(mc.z - 500)) / 100)
        self.t.time_s += dt
        return self.t

    def telemetry(self) -> Telemetry:
        return self.t

    def close(self) -> None:
        pass
