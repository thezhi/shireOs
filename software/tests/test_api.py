# SPDX-License-Identifier: Apache-2.0
import time

import pytest
from fastapi.testclient import TestClient

from shirealert.gateways import ConsoleGateway
from shireview.app import create_app
from shireview.db import Database

PASSWORD = "test-password"


@pytest.fixture()
def env(tmp_path):
    db = Database(tmp_path / "test.sqlite3")
    db.init()
    db.add_site("nsanje-c2", "Nsanje Cluster 2", district="Nsanje", kind="pond")
    token = db.add_device("SE-N1-0007", "nsanje-c2")
    db.add_contact("nsanje-c2", "0888000111", lang="en", role="watcher", name="Extension officer")
    db.add_contact("nsanje-c2", "0999123456", lang="ny", role="farmer", name="Farmer")
    gateway = ConsoleGateway()
    app = create_app(db, gateway=gateway, admin_password=PASSWORD, offline_check_s=0)
    with TestClient(app) as client:
        yield client, db, token, gateway


def batch(*readings, device="SE-N1-0007"):
    return {"v": 1, "device": device, "fw": "0.1.0", "readings": list(readings)}


def reading(seq, do=6.4, ts=None):
    return {
        "seq": seq,
        "ts": ts or int(time.time()) - 3600 + seq * 60,
        "do_mgl": do,
        "temp_c": 27.1,
        "ph": 7.4,
        "level_cm": None,
        "batt_v": 3.98,
        "rssi": -79,
        "alerts": [],
        "faults": 0,
    }


def auth(token):
    return {"Authorization": f"Bearer {token}"}


def test_health(env):
    client, *_ = env
    assert client.get("/healthz").text == "ok"


def test_ingest_requires_valid_token(env):
    client, _, token, _ = env
    assert client.post("/api/v1/readings", json=batch(reading(1))).status_code == 401
    assert client.post("/api/v1/readings", json=batch(reading(1)), headers=auth("nope")).status_code == 401
    r = client.post("/api/v1/readings", json=batch(reading(1), device="SE-N1-0099"), headers=auth(token))
    assert r.status_code == 403


def test_ingest_stores_and_deduplicates(env):
    client, db, token, _ = env
    r = client.post("/api/v1/readings", json=batch(reading(1), reading(2)), headers=auth(token))
    assert r.status_code == 200
    assert r.json()["accepted"] == 2
    r = client.post("/api/v1/readings", json=batch(reading(2), reading(3)), headers=auth(token))
    assert r.json() == {"accepted": 1, "duplicates": 1, "alerts": []}
    site = db.site("nsanje-c2")
    assert len(db.readings(site.id)) == 3


def test_bad_payloads_rejected(env):
    client, _, token, _ = env
    assert (
        client.post(
            "/api/v1/readings", json={"v": 2, "device": "SE-N1-0007", "readings": [reading(1)]}, headers=auth(token)
        ).status_code
        == 422
    )
    assert client.post("/api/v1/readings", json=batch(), headers=auth(token)).status_code == 422


def test_watchers_get_alerts_farmers_do_not_by_default(env):
    client, db, token, gateway = env
    r = client.post("/api/v1/readings", json=batch(reading(1, do=2.4), reading(2, do=2.4)), headers=auth(token))
    assert r.json()["alerts"] == ["DO_CRIT"]
    assert [to for to, _ in gateway.sent] == ["+265888000111"]
    assert "oxygen very low (2.4 mg/L)" in gateway.sent[0][1]
    log = db.alert_log(db.site("nsanje-c2").id)
    assert log[0]["code"] == "DO_CRIT" and log[0]["recipients"] == 1


def test_offline_and_back_online(env):
    client, db, token, gateway = env
    client.post("/api/v1/readings", json=batch(reading(1)), headers=auth(token))
    service = client.app.state.service
    assert service.check_offline(now=int(time.time()) + 4 * 3600) == ["nsanje-c2"]
    assert "no data from the station for 4 h" in gateway.sent[-1][1]
    assert service.check_offline(now=int(time.time()) + 5 * 3600) == []  # only once
    client.post("/api/v1/readings", json=batch(reading(2)), headers=auth(token))
    assert gateway.sent[-1][1] == "ShireAlert Nsanje Cluster 2: station back online."


def test_dashboard_needs_login(env):
    client, _, token, _ = env
    client.post("/api/v1/readings", json=batch(reading(1), reading(2, do=3.0)), headers=auth(token))
    assert client.get("/").status_code == 401
    assert client.get("/", auth=("admin", "wrong")).status_code == 401
    page = client.get("/", auth=("admin", PASSWORD))
    assert page.status_code == 200 and "Nsanje Cluster 2" in page.text
    site = client.get("/sites/nsanje-c2", auth=("admin", PASSWORD))
    assert site.status_code == 200 and "<svg" in site.text and "Alert limits" in site.text
    csv = client.get("/sites/nsanje-c2/readings.csv", auth=("admin", PASSWORD))
    assert csv.status_code == 200 and csv.text.count("\n") == 3
    api = client.get("/api/v1/sites", auth=("admin", PASSWORD)).json()
    assert api[0]["latest"]["do_mgl"] == 3.0
    assert client.get("/sites/nowhere", auth=("admin", PASSWORD)).status_code == 404


def test_dashboard_closed_without_password(tmp_path):
    app = create_app(Database(tmp_path / "x.sqlite3"), gateway=ConsoleGateway(), admin_password="", offline_check_s=0)
    with TestClient(app) as client:
        assert client.get("/", auth=("admin", "")).status_code == 503


def test_site_validation(tmp_path):
    db = Database(tmp_path / "v.sqlite3")
    db.init()
    with pytest.raises(ValueError):
        db.add_site("Bad Slug", "x")
    with pytest.raises(ValueError):
        db.add_site("ok-slug", "A name that is far too long for an SMS")
    db.add_site("ok-slug", "Fine")
    with pytest.raises(ValueError):
        db.add_contact("ok-slug", "not a phone")
    with pytest.raises(ValueError):
        db.set_limit("ok-slug", "NOPE", 1.0)
