# SPDX-License-Identifier: Apache-2.0
from shirealert.cli import main as shirealert_main
from shireview.charts import line_chart
from shireview.cli import main as shireview_main
from shireview.db import Database, normalize_phone


def test_chart_draws_lines_limits_and_gaps():
    pts = [(1_800_000_000 + i * 900, 5 + i * 0.1) for i in range(10)]
    pts += [(1_800_000_000 + 30_000 + i * 900, 6.0) for i in range(3)]  # gap of > 2 h
    svg = line_chart(pts, unit="mg/L", limits=[(3.0, "critical"), (4.0, "warning")], label="Oxygen")
    assert svg.startswith("<svg") and svg.endswith("</svg>")
    assert svg.count("<polyline") == 2
    assert 'class="limit critical"' in svg and "6.0 mg/L" in svg


def test_chart_without_data():
    assert "No data yet" in line_chart([(1, None)])


def test_phone_normalisation_matches_firmware():
    assert normalize_phone("0999 123 456") == "+265999123456"
    assert normalize_phone("265888000111") == "+265888000111"
    assert normalize_phone("00447700900123") == "+447700900123"
    assert normalize_phone("999123456") == "+265999123456"


def test_shireview_cli_setup(tmp_path, capsys):
    db = str(tmp_path / "cli.sqlite3")
    assert shireview_main(["--db", db, "init"]) == 0
    assert (
        shireview_main(
            [
                "--db",
                db,
                "add-site",
                "--slug",
                "lakeside",
                "--name",
                "Lakeside Cages",
                "--district",
                "Mangochi",
                "--kind",
                "cage",
            ]
        )
        == 0
    )
    assert shireview_main(["--db", db, "add-device", "--id", "SE-N1-0001", "--site", "lakeside"]) == 0
    token = capsys.readouterr().out.strip().splitlines()[-1]
    assert len(token) > 30
    assert Database(db).device_for_token(token)["id"] == "SE-N1-0001"
    assert (
        shireview_main(["--db", db, "set-limit", "--site", "lakeside", "--code", "LEVEL_HIGH", "--value", "off"]) == 0
    )
    assert shireview_main(["--db", db, "add-contact", "--site", "lakeside", "--phone", "0888000222"]) == 0
    site = Database(db).site("lakeside")
    assert len(Database(db).contacts(site.id)) == 1
    assert shireview_main(["--db", db, "remove-contact", "--site", "lakeside", "--phone", "+265888000222"]) == 0
    assert Database(db).contacts(site.id) == []
    assert shireview_main(["--db", db, "add-site", "--slug", "lakeside", "--name", "Dup"]) != 0


def test_shirealert_preview(capsys):
    assert shirealert_main(["preview", "--lang", "ny"]) == 0
    assert "longest" in capsys.readouterr().out
