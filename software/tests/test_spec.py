# SPDX-License-Identifier: Apache-2.0
import subprocess
import sys
from pathlib import Path

from shirealert.spec import LANGUAGES, METRICS, RULES, RULES_BY_CODE, load_messages

ROOT = Path(__file__).resolve().parents[2]


def test_rule_codes_unique_and_valid():
    codes = [r.code for r in RULES]
    assert len(codes) == len(set(codes))
    for r in RULES:
        assert r.metric in METRICS
        assert r.op in ("lt", "gt")
        assert r.severity in ("warning", "critical")
        assert r.confirm >= 1
        assert r.hysteresis >= 0
        if r.supersedes:
            assert r.supersedes in RULES_BY_CODE
            assert RULES_BY_CODE[r.supersedes].metric == r.metric
        if r.threshold is not None:
            assert METRICS[r.metric].min <= r.threshold <= METRICS[r.metric].max


def test_every_language_has_every_message():
    messages = load_messages()
    keys = {r.code for r in RULES} | {"SENSOR_FAULT", "CLEARED", "OFFLINE", "ONLINE"}
    for lang in LANGUAGES:
        assert keys <= set(messages[lang]), f"{lang} is missing {keys - set(messages[lang])}"


def test_firmware_tables_are_generated_from_this_spec():
    result = subprocess.run(
        [sys.executable, str(ROOT / "tools" / "gen_firmware_tables.py"), "--check"], capture_output=True, text=True
    )
    assert result.returncode == 0, result.stdout + result.stderr
