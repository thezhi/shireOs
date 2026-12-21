# SPDX-License-Identifier: Apache-2.0
"""SMS gateways for ShireAlert.

Pick one with SHIREALERT_GATEWAY:
  console        print messages (default; for testing)
  africastalking Africa's Talking SMS API (set AT_USERNAME, AT_API_KEY, optional AT_SENDER_ID)
  webhook        POST {"to": ..., "message": ...} to SHIREALERT_WEBHOOK_URL with
                 an optional bearer token in SHIREALERT_WEBHOOK_TOKEN
"""

from __future__ import annotations

import logging
import os
from dataclasses import dataclass, field
from typing import Protocol

import httpx

log = logging.getLogger("shirealert")


class SmsGateway(Protocol):
    name: str

    def send(self, to: str, message: str) -> bool: ...


@dataclass
class ConsoleGateway:
    """Logs messages and keeps them in memory. Used by default and in tests."""

    name: str = "console"
    sent: list[tuple[str, str]] = field(default_factory=list)

    def send(self, to: str, message: str) -> bool:
        self.sent.append((to, message))
        log.info("SMS to %s: %s", to, message)
        return True


@dataclass
class AfricasTalkingGateway:
    """Africa's Talking bulk SMS API. Check that your account covers your network."""

    username: str
    api_key: str
    sender_id: str | None = None
    sandbox: bool = False
    timeout_s: float = 15.0
    name: str = "africastalking"

    @property
    def url(self) -> str:
        host = "api.sandbox.africastalking.com" if self.sandbox else "api.africastalking.com"
        return f"https://{host}/version1/messaging"

    def send(self, to: str, message: str) -> bool:
        data = {"username": self.username, "to": to, "message": message}
        if self.sender_id:
            data["from"] = self.sender_id
        headers = {"apiKey": self.api_key, "Accept": "application/json"}
        try:
            r = httpx.post(self.url, data=data, headers=headers, timeout=self.timeout_s)
            r.raise_for_status()
            recipients = r.json().get("SMSMessageData", {}).get("Recipients", [])
            ok = any(x.get("status") in ("Success", "Sent", "Queued") for x in recipients)
            if not ok:
                log.warning("Africa's Talking did not accept SMS to %s: %s", to, r.text[:200])
            return ok
        except (httpx.HTTPError, ValueError) as exc:
            log.error("SMS to %s failed: %s", to, exc)
            return False


@dataclass
class WebhookGateway:
    """Hand messages to another service, such as an SMS modem server."""

    url: str
    token: str | None = None
    timeout_s: float = 15.0
    name: str = "webhook"

    def send(self, to: str, message: str) -> bool:
        headers = {"Authorization": f"Bearer {self.token}"} if self.token else {}
        try:
            r = httpx.post(self.url, json={"to": to, "message": message}, headers=headers, timeout=self.timeout_s)
            return 200 <= r.status_code < 300
        except httpx.HTTPError as exc:
            log.error("SMS webhook to %s failed: %s", to, exc)
            return False


def gateway_from_env(env: dict[str, str] | None = None) -> SmsGateway:
    env = dict(os.environ if env is None else env)
    kind = env.get("SHIREALERT_GATEWAY", "console").lower()
    if kind == "console":
        return ConsoleGateway()
    if kind == "africastalking":
        return AfricasTalkingGateway(
            username=env["AT_USERNAME"],
            api_key=env["AT_API_KEY"],
            sender_id=env.get("AT_SENDER_ID") or None,
            sandbox=env.get("AT_SANDBOX", "0") == "1",
        )
    if kind == "webhook":
        return WebhookGateway(url=env["SHIREALERT_WEBHOOK_URL"], token=env.get("SHIREALERT_WEBHOOK_TOKEN"))
    raise ValueError(f"unknown SHIREALERT_GATEWAY: {kind}")
