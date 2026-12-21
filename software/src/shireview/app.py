# SPDX-License-Identifier: Apache-2.0
"""ShireView web app: the ingest API for ShireNodes and the dashboard."""

import asyncio
import contextlib
import csv
import io
import os
import secrets
import time
from importlib import resources
from typing import Annotated

from fastapi import Depends, FastAPI, Header, HTTPException, Request, status
from fastapi.responses import HTMLResponse, PlainTextResponse, Response
from fastapi.security import HTTPBasic, HTTPBasicCredentials
from fastapi.staticfiles import StaticFiles
from fastapi.templating import Jinja2Templates
from markupsafe import Markup

from shirealert.gateways import SmsGateway, gateway_from_env
from shirealert.rules import EngineState
from shirealert.spec import METRICS, RULES
from shireprotocol import METRIC_KEYS, BatchIn

from . import __version__
from .charts import line_chart
from .db import Database, Site
from .service import AlertService

_basic = HTTPBasic(auto_error=False)
_pkg = resources.files("shireview")


def _age(seconds: int | None) -> str:
    if seconds is None:
        return "never"
    if seconds < 90:
        return "just now"
    if seconds < 5400:
        return f"{seconds // 60} min ago"
    if seconds < 172800:
        return f"{seconds // 3600} h ago"
    return f"{seconds // 86400} days ago"


def create_app(
    db: Database | str | None = None,
    gateway: SmsGateway | None = None,
    admin_password: str | None = None,
    offline_check_s: int | None = None,
) -> FastAPI:
    """Build the app. Settings fall back to environment variables:
    SHIREVIEW_DB, SHIREVIEW_ADMIN_PASSWORD, SHIREVIEW_OFFLINE_CHECK_S, SHIREALERT_GATEWAY."""
    if db is None:
        db = os.environ.get("SHIREVIEW_DB", "shireview.sqlite3")
    database = db if isinstance(db, Database) else Database(db)
    database.init()
    service = AlertService(database, gateway or gateway_from_env())
    password = admin_password if admin_password is not None else os.environ.get("SHIREVIEW_ADMIN_PASSWORD")
    if offline_check_s is None:
        offline_check_s = int(os.environ.get("SHIREVIEW_OFFLINE_CHECK_S", "300"))

    @contextlib.asynccontextmanager
    async def lifespan(_app: FastAPI):
        task = None
        if offline_check_s > 0:

            async def loop() -> None:
                while True:
                    await asyncio.sleep(offline_check_s)
                    await asyncio.to_thread(service.check_offline)

            task = asyncio.create_task(loop())
        yield
        if task:
            task.cancel()

    app = FastAPI(
        title="ShireView",
        version=__version__,
        lifespan=lifespan,
        description="ShireEye fish-farm monitoring: ShireNode ingest API and dashboard.",
    )
    app.state.db = database
    app.state.service = service
    templates = Jinja2Templates(directory=str(_pkg / "templates"))
    app.mount("/static", StaticFiles(directory=str(_pkg / "static")), name="static")

    def require_admin(creds: Annotated[HTTPBasicCredentials | None, Depends(_basic)]) -> str:
        if not password:
            raise HTTPException(
                status.HTTP_503_SERVICE_UNAVAILABLE, "Set SHIREVIEW_ADMIN_PASSWORD to open the dashboard."
            )
        ok = (
            creds is not None
            and secrets.compare_digest(creds.username.encode(), b"admin")
            and secrets.compare_digest(creds.password.encode(), password.encode())
        )
        if not ok:
            raise HTTPException(
                status.HTTP_401_UNAUTHORIZED, "Login required", headers={"WWW-Authenticate": 'Basic realm="ShireView"'}
            )
        return "admin"

    def site_or_404(slug: str) -> Site:
        site = database.site(slug)
        if site is None:
            raise HTTPException(status.HTTP_404_NOT_FOUND, "No such site")
        return site

    # --- API for ShireNodes ---------------------------------------------------
    @app.get("/healthz", response_class=PlainTextResponse)
    def healthz() -> str:
        return "ok"

    @app.post("/api/v1/readings")
    def post_readings(batch: BatchIn, authorization: Annotated[str | None, Header()] = None) -> dict:
        if not authorization or not authorization.startswith("Bearer "):
            raise HTTPException(status.HTTP_401_UNAUTHORIZED, "Bearer token required")
        device = database.device_for_token(authorization.removeprefix("Bearer ").strip())
        if device is None:
            raise HTTPException(status.HTTP_401_UNAUTHORIZED, "Unknown device token")
        if device["id"] != batch.device:
            raise HTTPException(status.HTTP_403_FORBIDDEN, "Token belongs to another device")
        site = database.site_by_id(device["site_id"])
        assert site is not None
        result = service.ingest(device["id"], site, batch.fw, batch.readings)
        return {
            "accepted": result.accepted,
            "duplicates": result.duplicates,
            "alerts": [e.code or f"FAULT:{e.metric}" for e in result.events],
        }

    # --- API for people ------------------------------------------------------
    def site_summary(site: Site) -> dict:
        latest = database.latest_reading(site.id)
        state = EngineState.from_dict(database.alert_state(site.id))
        now = int(time.time())
        return {
            "slug": site.slug,
            "name": site.name,
            "district": site.district,
            "kind": site.kind,
            "offline": site.offline_alerted,
            "last_seen_s": None if latest is None else now - latest["received_at"],
            "latest": None if latest is None else {k: latest[k] for k in ("ts", *METRIC_KEYS, "rssi")},
            "alerts": state.active_codes(),
            "faults": sorted(state.faults),
        }

    @app.get("/api/v1/sites")
    def api_sites(_: Annotated[str, Depends(require_admin)]) -> list[dict]:
        return [site_summary(s) for s in database.sites()]

    @app.get("/api/v1/sites/{slug}/readings")
    def api_readings(slug: str, _: Annotated[str, Depends(require_admin)], days: float = 7) -> list[dict]:
        site = site_or_404(slug)
        since = int(time.time() - days * 86400)
        return [
            {k: r[k] for k in ("device_id", "seq", "ts", *METRIC_KEYS, "rssi", "node_alerts")}
            for r in database.readings(site.id, since)
        ]

    @app.get("/sites/{slug}/readings.csv")
    def csv_export(slug: str, _: Annotated[str, Depends(require_admin)], days: float = 30) -> Response:
        site = site_or_404(slug)
        buf = io.StringIO()
        w = csv.writer(buf)
        cols = ("ts", "device_id", "seq", *METRIC_KEYS, "rssi", "node_alerts")
        w.writerow(("time_utc", *cols))
        for r in database.readings(site.id, int(time.time() - days * 86400), limit=200_000):
            w.writerow((time.strftime("%Y-%m-%d %H:%M:%S", time.gmtime(r["ts"])), *(r[c] for c in cols)))
        return Response(
            buf.getvalue(),
            media_type="text/csv",
            headers={"Content-Disposition": f'attachment; filename="{site.slug}-readings.csv"'},
        )

    # --- Dashboard ---------------------------------------------------------
    @app.get("/", response_class=HTMLResponse)
    def index(request: Request, _: Annotated[str, Depends(require_admin)]) -> HTMLResponse:
        sites = [site_summary(s) for s in database.sites()]
        for s in sites:
            s["age"] = _age(s["last_seen_s"])
        return templates.TemplateResponse(
            request, "index.html", {"sites": sites, "metrics": METRICS, "version": __version__}
        )

    @app.get("/sites/{slug}", response_class=HTMLResponse)
    def site_page(
        slug: str, request: Request, _: Annotated[str, Depends(require_admin)], days: float = 7
    ) -> HTMLResponse:
        site = site_or_404(slug)
        summary = site_summary(site)
        summary["age"] = _age(summary["last_seen_s"])
        rows = database.readings(site.id, int(time.time() - days * 86400))
        limits = database.limits(site.id)
        charts = []
        for key, metric in METRICS.items():
            pts = [(r["ts"], r[key]) for r in rows]
            if not any(v is not None for _, v in pts):
                continue
            lims = [(limits[r.code], r.severity) for r in RULES if r.metric == key and limits[r.code] is not None]
            charts.append(
                {
                    "metric": metric,
                    "svg": Markup(
                        line_chart(pts, unit=metric.unit, limits=lims, decimals=metric.decimals, label=metric.label_en)
                    ),
                }
            )
        return templates.TemplateResponse(
            request,
            "site.html",
            {
                "site": site,
                "summary": summary,
                "charts": charts,
                "days": days,
                "log": database.alert_log(site.id),
                "devices": database.devices(site.id),
                "limits": limits,
                "rules": RULES,
                "metrics": METRICS,
                "version": __version__,
                "fmt_time": lambda ts: time.strftime("%d %b %Y %H:%M UTC", time.gmtime(ts)),
            },
        )

    return app
