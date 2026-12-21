# SPDX-License-Identifier: Apache-2.0
"""Server-side ShireAlert.

The ShireNode texts farmers itself, so alerts still arrive when the internet
is down. ShireView adds what a station cannot do on its own:
  * tells watchers (extension officers, ShireCare, researchers) about every alert,
  * notices when a station goes silent (power, theft, no signal),
  * optionally texts farmers for stations without an SMS plan (sms_farmers).
"""

from __future__ import annotations

import logging
import time
from dataclasses import dataclass

from shirealert.gateways import SmsGateway
from shirealert.messages import format_event, format_offline, format_online
from shirealert.rules import AlertEngine, EngineState, Event
from shireprotocol import ReadingIn

from .db import Database, Site

log = logging.getLogger("shireview")


@dataclass
class IngestResult:
    accepted: int
    duplicates: int
    events: list[Event]


class AlertService:
    def __init__(self, db: Database, gateway: SmsGateway):
        self.db = db
        self.gateway = gateway

    def recipients(self, site: Site) -> list:
        contacts = self.db.contacts(site.id)
        return [c for c in contacts if c["role"] == "watcher" or (site.sms_farmers and c["role"] == "farmer")]

    def ingest(
        self, device_id: str, site: Site, fw: str, readings: list[ReadingIn], received_at: int | None = None
    ) -> IngestResult:
        received_at = int(time.time()) if received_at is None else received_at
        self.db.touch_device(device_id, fw)
        new = [
            r
            for r in sorted(readings, key=lambda r: r.seq)
            if self.db.insert_reading(device_id, site.id, r, received_at)
        ]
        events: list[Event] = []
        if new:
            if site.offline_alerted:
                self._send_all(
                    site, received_at, "online", None, None, None, "info", lambda lang: format_online(site.name, lang)
                )
                self.db.set_offline_alerted(site.id, False)
            state = EngineState.from_dict(self.db.alert_state(site.id))
            engine = AlertEngine(self.db.limits(site.id))
            for r in new:
                now_s = r.ts if r.ts > 1_577_836_800 else received_at
                for event in engine.evaluate(state, r.values(), now_s):
                    events.append(event)
                    self._send_all(
                        site,
                        now_s,
                        event.type,
                        event.code,
                        event.metric,
                        event.value,
                        event.severity,
                        lambda lang, e=event: format_event(e, site.name, lang),
                    )
            self.db.save_alert_state(site.id, state.to_dict())
        return IngestResult(accepted=len(new), duplicates=len(readings) - len(new), events=events)

    def check_offline(self, now: int | None = None) -> list[str]:
        """Alert watchers about stations that have gone quiet. Run every few minutes."""
        now = int(time.time()) if now is None else now
        flagged = []
        for site in self.db.sites():
            latest = self.db.latest_reading(site.id)
            if latest is None or site.offline_alerted:
                continue
            silent_s = now - latest["received_at"]
            if silent_s >= site.offline_hours * 3600:
                hours = silent_s // 3600
                self._send_all(
                    site,
                    now,
                    "offline",
                    None,
                    None,
                    None,
                    "warning",
                    lambda lang, h=hours, s=site: format_offline(s.name, int(h), lang),
                )
                self.db.set_offline_alerted(site.id, True)
                flagged.append(site.slug)
        return flagged

    def _send_all(self, site: Site, ts: int, type_: str, code, metric, value, severity, make_text) -> None:
        sent = 0
        for contact in self.recipients(site):
            text = make_text(contact["lang"])
            if self.gateway.send(contact["phone"], text):
                sent += 1
        self.db.log_alert(site.id, ts, type_, code, metric, value, severity, make_text("en"), sent)
        log.info("%s %s %s: %d recipients", site.slug, type_, code or "", sent)
