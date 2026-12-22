# SPDX-License-Identifier: Apache-2.0
"""SQLite storage for ShireView. One file, no server to run."""

from __future__ import annotations

import hashlib
import hmac
import json
import re
import secrets
import sqlite3
import time
from collections.abc import Iterator
from contextlib import contextmanager
from dataclasses import dataclass
from pathlib import Path

from shirealert.spec import LANGUAGES, RULES_BY_CODE, default_limits
from shireprotocol import METRIC_KEYS, ReadingIn

SCHEMA = """
CREATE TABLE IF NOT EXISTS sites (
  id INTEGER PRIMARY KEY,
  slug TEXT UNIQUE NOT NULL,
  name TEXT NOT NULL,
  district TEXT NOT NULL DEFAULT '',
  kind TEXT NOT NULL DEFAULT 'pond',
  offline_hours INTEGER NOT NULL DEFAULT 3,
  sms_farmers INTEGER NOT NULL DEFAULT 0,
  offline_alerted INTEGER NOT NULL DEFAULT 0,
  created_at INTEGER NOT NULL
);
CREATE TABLE IF NOT EXISTS devices (
  id TEXT PRIMARY KEY,
  site_id INTEGER NOT NULL REFERENCES sites(id),
  token_hash TEXT NOT NULL,
  fw TEXT NOT NULL DEFAULT '',
  created_at INTEGER NOT NULL,
  last_seen_at INTEGER
);
CREATE TABLE IF NOT EXISTS contacts (
  id INTEGER PRIMARY KEY,
  site_id INTEGER NOT NULL REFERENCES sites(id),
  name TEXT NOT NULL DEFAULT '',
  phone TEXT NOT NULL,
  lang TEXT NOT NULL DEFAULT 'en',
  role TEXT NOT NULL DEFAULT 'watcher',
  UNIQUE(site_id, phone)
);
CREATE TABLE IF NOT EXISTS limits (
  site_id INTEGER NOT NULL REFERENCES sites(id),
  code TEXT NOT NULL,
  threshold REAL,
  PRIMARY KEY (site_id, code)
);
CREATE TABLE IF NOT EXISTS readings (
  id INTEGER PRIMARY KEY,
  device_id TEXT NOT NULL REFERENCES devices(id),
  site_id INTEGER NOT NULL REFERENCES sites(id),
  seq INTEGER NOT NULL,
  ts INTEGER NOT NULL,
  received_at INTEGER NOT NULL,
  do_mgl REAL, temp_c REAL, ph REAL, level_cm REAL, batt_v REAL,
  rssi INTEGER,
  node_alerts TEXT NOT NULL DEFAULT '',
  faults INTEGER NOT NULL DEFAULT 0,
  UNIQUE (device_id, seq)
);
CREATE INDEX IF NOT EXISTS readings_site_ts ON readings(site_id, ts);
CREATE TABLE IF NOT EXISTS alert_state (
  site_id INTEGER PRIMARY KEY REFERENCES sites(id),
  state_json TEXT NOT NULL
);
CREATE TABLE IF NOT EXISTS alert_log (
  id INTEGER PRIMARY KEY,
  site_id INTEGER NOT NULL REFERENCES sites(id),
  ts INTEGER NOT NULL,
  type TEXT NOT NULL,
  code TEXT,
  metric TEXT,
  value REAL,
  severity TEXT NOT NULL,
  message TEXT NOT NULL,
  recipients INTEGER NOT NULL DEFAULT 0
);
CREATE INDEX IF NOT EXISTS alert_log_site_ts ON alert_log(site_id, ts);
"""

SLUG_RE = re.compile(r"^[a-z0-9][a-z0-9-]{1,40}$")
SITE_KINDS = ("pond", "cage", "hatchery", "tank", "other")
ROLES = ("watcher", "farmer")


def hash_token(token: str) -> str:
    return hashlib.sha256(token.encode("utf-8")).hexdigest()


@dataclass
class Site:
    id: int
    slug: str
    name: str
    district: str
    kind: str
    offline_hours: int
    sms_farmers: bool
    offline_alerted: bool


class Database:
    def __init__(self, path: str | Path):
        self.path = str(path)

    @contextmanager
    def connect(self) -> Iterator[sqlite3.Connection]:
        conn = sqlite3.connect(self.path, timeout=30)
        conn.row_factory = sqlite3.Row
        conn.execute("PRAGMA foreign_keys = ON")
        try:
            yield conn
            conn.commit()
        except Exception:
            conn.rollback()
            raise
        finally:
            conn.close()

    def init(self) -> None:
        with self.connect() as conn:
            conn.execute("PRAGMA journal_mode = WAL")
            conn.executescript(SCHEMA)

    # --- sites -------------------------------------------------------------
    def add_site(
        self,
        slug: str,
        name: str,
        district: str = "",
        kind: str = "pond",
        offline_hours: int = 3,
        sms_farmers: bool = False,
    ) -> Site:
        if not SLUG_RE.match(slug):
            raise ValueError("slug: lower-case letters, digits and '-' only, 2 to 41 characters")
        if kind not in SITE_KINDS:
            raise ValueError(f"kind must be one of {SITE_KINDS}")
        if len(name) > 20:
            raise ValueError("site name must be 20 characters or fewer, to fit in an SMS")
        try:
            with self.connect() as conn:
                conn.execute(
                    "INSERT INTO sites (slug, name, district, kind, offline_hours, sms_farmers, created_at) "
                    "VALUES (?, ?, ?, ?, ?, ?, ?)",
                    (slug, name, district, kind, offline_hours, int(sms_farmers), int(time.time())),
                )
        except sqlite3.IntegrityError as exc:
            raise ValueError(f"a site called {slug} already exists") from exc
        site = self.site(slug)
        assert site is not None
        return site

    def site(self, slug: str) -> Site | None:
        with self.connect() as conn:
            row = conn.execute("SELECT * FROM sites WHERE slug = ?", (slug,)).fetchone()
        return _site(row) if row else None

    def site_by_id(self, site_id: int) -> Site | None:
        with self.connect() as conn:
            row = conn.execute("SELECT * FROM sites WHERE id = ?", (site_id,)).fetchone()
        return _site(row) if row else None

    def sites(self) -> list[Site]:
        with self.connect() as conn:
            rows = conn.execute("SELECT * FROM sites ORDER BY name").fetchall()
        return [_site(r) for r in rows]

    def set_offline_alerted(self, site_id: int, value: bool) -> None:
        with self.connect() as conn:
            conn.execute("UPDATE sites SET offline_alerted = ? WHERE id = ?", (int(value), site_id))

    # --- devices -----------------------------------------------------------
    def add_device(self, device_id: str, site_slug: str) -> str:
        """Register a ShireNode and return its new token (shown once)."""
        site = self.site(site_slug)
        if site is None:
            raise ValueError(f"no site {site_slug}")
        if not re.match(r"^[A-Za-z0-9._-]{3,32}$", device_id):
            raise ValueError("device id may use letters, digits, '.', '_' and '-' only")
        token = secrets.token_urlsafe(32)
        try:
            with self.connect() as conn:
                conn.execute(
                    "INSERT INTO devices (id, site_id, token_hash, created_at) VALUES (?, ?, ?, ?)",
                    (device_id, site.id, hash_token(token), int(time.time())),
                )
        except sqlite3.IntegrityError as exc:
            raise ValueError(f"station {device_id} is already registered; use rotate-token") from exc
        return token

    def rotate_token(self, device_id: str) -> str:
        token = secrets.token_urlsafe(32)
        with self.connect() as conn:
            cur = conn.execute("UPDATE devices SET token_hash = ? WHERE id = ?", (hash_token(token), device_id))
            if cur.rowcount == 0:
                raise ValueError(f"no device {device_id}")
        return token

    def device_for_token(self, token: str) -> sqlite3.Row | None:
        wanted = hash_token(token)
        with self.connect() as conn:
            row = conn.execute("SELECT * FROM devices WHERE token_hash = ?", (wanted,)).fetchone()
        if row and hmac.compare_digest(row["token_hash"], wanted):
            return row
        return None

    def touch_device(self, device_id: str, fw: str) -> None:
        with self.connect() as conn:
            conn.execute("UPDATE devices SET last_seen_at = ?, fw = ? WHERE id = ?", (int(time.time()), fw, device_id))

    def devices(self, site_id: int) -> list[sqlite3.Row]:
        with self.connect() as conn:
            return conn.execute("SELECT id, fw, last_seen_at FROM devices WHERE site_id = ?", (site_id,)).fetchall()

    # --- contacts and limits ---------------------------------------------
    def add_contact(self, site_slug: str, phone: str, lang: str = "en", role: str = "watcher", name: str = "") -> None:
        site = self.site(site_slug)
        if site is None:
            raise ValueError(f"no site {site_slug}")
        if lang not in LANGUAGES:
            raise ValueError(f"lang must be one of {LANGUAGES}")
        if role not in ROLES:
            raise ValueError(f"role must be one of {ROLES}")
        with self.connect() as conn:
            conn.execute(
                "INSERT INTO contacts (site_id, name, phone, lang, role) VALUES (?, ?, ?, ?, ?) "
                "ON CONFLICT(site_id, phone) DO UPDATE SET name = excluded.name, lang = excluded.lang, "
                "role = excluded.role",
                (site.id, name, normalize_phone(phone), lang, role),
            )

    def remove_contact(self, site_slug: str, phone: str) -> bool:
        """Delete one phone number from a site (on request or at handover). True if a row was removed."""
        site = self.site(site_slug)
        if site is None:
            raise ValueError(f"no site {site_slug}")
        with self.connect() as conn:
            cur = conn.execute(
                "DELETE FROM contacts WHERE site_id = ? AND phone = ?", (site.id, normalize_phone(phone))
            )
            return cur.rowcount > 0

    def contacts(self, site_id: int) -> list[sqlite3.Row]:
        with self.connect() as conn:
            return conn.execute("SELECT * FROM contacts WHERE site_id = ? ORDER BY role, name", (site_id,)).fetchall()

    def set_limit(self, site_slug: str, code: str, threshold: float | None) -> None:
        site = self.site(site_slug)
        if site is None:
            raise ValueError(f"no site {site_slug}")
        if code not in RULES_BY_CODE:
            raise ValueError(f"unknown alert code {code}")
        with self.connect() as conn:
            conn.execute(
                "INSERT INTO limits (site_id, code, threshold) VALUES (?, ?, ?) "
                "ON CONFLICT(site_id, code) DO UPDATE SET threshold = excluded.threshold",
                (site.id, code, threshold),
            )

    def limits(self, site_id: int) -> dict[str, float | None]:
        limits = default_limits()
        with self.connect() as conn:
            for row in conn.execute("SELECT code, threshold FROM limits WHERE site_id = ?", (site_id,)):
                limits[row["code"]] = row["threshold"]
        return limits

    # --- readings ----------------------------------------------------------
    def insert_reading(self, device_id: str, site_id: int, r: ReadingIn, received_at: int) -> bool:
        """Store one reading. Returns False if the station already sent it."""
        ts = r.ts if r.ts > 1_577_836_800 else received_at  # before 2020 means "no clock yet"
        with self.connect() as conn:
            cur = conn.execute(
                "INSERT OR IGNORE INTO readings (device_id, site_id, seq, ts, received_at, do_mgl, temp_c, ph, "
                "level_cm, batt_v, rssi, node_alerts, faults) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)",
                (
                    device_id,
                    site_id,
                    r.seq,
                    ts,
                    received_at,
                    r.do_mgl,
                    r.temp_c,
                    r.ph,
                    r.level_cm,
                    r.batt_v,
                    r.rssi,
                    ",".join(r.alerts),
                    r.faults,
                ),
            )
            return cur.rowcount == 1

    def readings(self, site_id: int, since_ts: int = 0, limit: int = 5000) -> list[sqlite3.Row]:
        with self.connect() as conn:
            return conn.execute(
                "SELECT * FROM readings WHERE site_id = ? AND ts >= ? ORDER BY ts LIMIT ?",
                (site_id, since_ts, limit),
            ).fetchall()

    def latest_reading(self, site_id: int) -> sqlite3.Row | None:
        with self.connect() as conn:
            return conn.execute(
                "SELECT * FROM readings WHERE site_id = ? ORDER BY ts DESC, id DESC LIMIT 1", (site_id,)
            ).fetchone()

    # --- alert state and log ------------------------------------------------
    def alert_state(self, site_id: int) -> dict | None:
        with self.connect() as conn:
            row = conn.execute("SELECT state_json FROM alert_state WHERE site_id = ?", (site_id,)).fetchone()
        return json.loads(row["state_json"]) if row else None

    def save_alert_state(self, site_id: int, state: dict) -> None:
        with self.connect() as conn:
            conn.execute(
                "INSERT INTO alert_state (site_id, state_json) VALUES (?, ?) "
                "ON CONFLICT(site_id) DO UPDATE SET state_json = excluded.state_json",
                (site_id, json.dumps(state)),
            )

    def log_alert(
        self,
        site_id: int,
        ts: int,
        type_: str,
        code: str | None,
        metric: str | None,
        value: float | None,
        severity: str,
        message: str,
        recipients: int,
    ) -> None:
        with self.connect() as conn:
            conn.execute(
                "INSERT INTO alert_log (site_id, ts, type, code, metric, value, severity, message, recipients) "
                "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)",
                (site_id, ts, type_, code, metric, value, severity, message, recipients),
            )

    def alert_log(self, site_id: int, limit: int = 50) -> list[sqlite3.Row]:
        with self.connect() as conn:
            return conn.execute(
                "SELECT * FROM alert_log WHERE site_id = ? ORDER BY ts DESC, id DESC LIMIT ?", (site_id, limit)
            ).fetchall()


def _site(row: sqlite3.Row) -> Site:
    return Site(
        id=row["id"],
        slug=row["slug"],
        name=row["name"],
        district=row["district"],
        kind=row["kind"],
        offline_hours=row["offline_hours"],
        sms_farmers=bool(row["sms_farmers"]),
        offline_alerted=bool(row["offline_alerted"]),
    )


def normalize_phone(phone: str, country_code: str = "265") -> str:
    """E.164 form, matching the firmware: 0999123456 -> +265999123456."""
    raw = phone.strip()
    plus = raw.startswith("+")
    digits = re.sub(r"[\s\-()]", "", raw.lstrip("+"))
    if not digits.isdigit():
        raise ValueError(f"not a phone number: {phone!r}")
    if plus:
        e164 = digits
    elif digits.startswith("00"):
        e164 = digits[2:]
    elif digits.startswith("0"):
        e164 = country_code + digits[1:]
    elif digits.startswith(country_code):
        e164 = digits
    elif len(digits) == 9:
        e164 = country_code + digits
    else:
        e164 = digits
    if not 8 <= len(e164) <= 15:
        raise ValueError(f"not a phone number: {phone!r}")
    return "+" + e164


__all__ = ["Database", "Site", "hash_token", "normalize_phone", "METRIC_KEYS"]
