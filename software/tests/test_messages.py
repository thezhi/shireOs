# SPDX-License-Identifier: Apache-2.0
import re

import pytest

from shirealert.messages import format_event, format_offline, format_online, format_template, is_gsm7, sms_length
from shirealert.rules import CLEARED, FAULT, RAISED, Event
from shirealert.spec import LANGUAGES, RULES, load_messages

SITE20 = "ABCDEFGHIJKLMNOPQRST"


@pytest.mark.parametrize("lang", LANGUAGES)
def test_every_template_fits_one_gsm7_sms(lang):
    for key, template in load_messages()[lang].items():
        placeholders = set(re.findall(r"\{(\w+)\}", template))
        assert placeholders <= {"site", "value", "unit", "label", "metric", "hours"}, key
        metric = next((r.metric for r in RULES if r.code == key), "level_cm")
        text = format_template(template, SITE20, metric, 999.99, lang, hours=999)
        assert is_gsm7(text), f"{lang}/{key} has characters outside GSM-7: {text}"
        assert sms_length(text) <= 160, f"{lang}/{key} is {sms_length(text)} characters"


def test_event_text_matches_firmware():
    e = Event(RAISED, "DO_CRIT", "do_mgl", 2.53, "critical")
    assert format_event(e, "Mwanza Pond 3") == (
        "ShireAlert Mwanza Pond 3: oxygen very low (2.5 mg/L). Stop feeding, aerate or add fresh water. "
        "After dark wait for first light."
    )
    assert (
        format_event(Event(CLEARED, "PH_HIGH", "ph", 7.24, "warning"), "Lakeside Cage 1")
        == "ShireAlert Lakeside Cage 1: pH back to normal (7.2)."
    )
    assert (
        format_event(Event(FAULT, None, "temp_c", -999.0, "warning"), "Site")
        == "ShireAlert Site: Temperature sensor fault. Call ShireCare to check the station."
    )


def test_chichewa_and_unknown_language_fallback():
    e = Event(RAISED, "DO_CRIT", "do_mgl", 2.5, "critical")
    assert "mpweya m'madzi watsika kwambiri (2.5 mg/L)" in format_event(e, "X", "ny")
    assert format_event(e, "X", "fr") == format_event(e, "X", "en")


def test_offline_messages():
    assert format_offline("Pond 3", 4) == (
        "ShireAlert Pond 3: no data from the station for 4 h. Check power and signal, or call ShireCare."
    )
    assert format_online("Pond 3") == "ShireAlert Pond 3: station back online."


def test_gsm7_helpers():
    assert is_gsm7("Mpweya m'madzi (3.1 mg/L)")
    assert not is_gsm7("oxygen 3.1 mg/L \u2193")
    assert sms_length("a[b]") == 6
