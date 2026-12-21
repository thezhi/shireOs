# SPDX-License-Identifier: Apache-2.0
"""SMS texts for ShireAlert, matching firmware/shirenode/lib/shirecore/src/messages.cpp."""

from __future__ import annotations

from .rules import CLEARED, FAULT, Event
from .spec import METRICS, load_messages

SMS_MAX = 160

# GSM 03.38 basic character set and extension table (extension chars count twice).
_GSM7_BASIC = (
    "@£$¥èéùìòÇ\nØø\rÅåΔ_ΦΓΛΩΠΨΣΘΞÆæßÉ !\"#¤%&'()*+,-./0123456789:;<=>?"
    "¡ABCDEFGHIJKLMNOPQRSTUVWXYZÄÖÑÜ§¿abcdefghijklmnopqrstuvwxyzäöñüà"
)
_GSM7_EXT = "^{}\\[~]|€\f"


def is_gsm7(text: str) -> bool:
    return all(c in _GSM7_BASIC or c in _GSM7_EXT for c in text)


def sms_length(text: str) -> int:
    """Length in GSM-7 septets (extension characters take two)."""
    return sum(2 if c in _GSM7_EXT else 1 for c in text)


def format_value(metric: str, value: float | None) -> str:
    if value is None:
        return "--"
    return f"{value:.{METRICS[metric].decimals}f}"


def format_template(
    template: str,
    site: str,
    metric: str = "level_cm",
    value: float | None = None,
    lang: str = "en",
    hours: int | None = None,
) -> str:
    m = METRICS[metric]
    text = template
    for key, rep in (
        ("{site}", site),
        ("{value}", format_value(metric, value)),
        ("{unit}", m.unit),
        ("{label}", m.label(lang)),
        ("{metric}", m.label(lang)),
        ("{hours}", "" if hours is None else str(hours)),
    ):
        text = text.replace(key, rep)
    while " )" in text:  # empty unit, e.g. "(7.2 )" for pH
        text = text.replace(" )", ")")
    return text


def message_key(event: Event) -> str:
    if event.type == CLEARED:
        return "CLEARED"
    if event.type == FAULT:
        return "SENSOR_FAULT"
    return str(event.code)


def format_event(event: Event, site: str, lang: str = "en") -> str:
    messages = load_messages()
    table = messages.get(lang) or messages["en"]
    return format_template(table[message_key(event)], site, event.metric, event.value, lang)


def format_offline(site: str, hours: int, lang: str = "en") -> str:
    messages = load_messages()
    table = messages.get(lang) or messages["en"]
    return format_template(table["OFFLINE"], site, lang=lang, hours=hours)


def format_online(site: str, lang: str = "en") -> str:
    messages = load_messages()
    table = messages.get(lang) or messages["en"]
    return format_template(table["ONLINE"], site, lang=lang)
