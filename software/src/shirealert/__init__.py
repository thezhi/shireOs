# SPDX-License-Identifier: Apache-2.0
"""ShireAlert: alert rules and SMS messages for the ShireEye system.

The rules and texts live in ``shirealert/spec`` and are shared with the
ShireNode firmware, so the station and the server judge water the same way.
"""

from .messages import format_event, format_template, is_gsm7, sms_length
from .rules import AlertEngine, EngineState, Event
from .spec import METRICS, RULES, load_messages, load_rules

__all__ = [
    "AlertEngine",
    "EngineState",
    "Event",
    "METRICS",
    "RULES",
    "format_event",
    "format_template",
    "is_gsm7",
    "load_messages",
    "load_rules",
    "sms_length",
]

__version__ = "0.1.1"
