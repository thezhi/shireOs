# SPDX-License-Identifier: Apache-2.0
"""Cage inspection reports: a one-page HTML file to share with the farmer, and CSV."""

from __future__ import annotations

import csv
import io
import time
from html import escape

from .inspection import FINDING_KINDS, InspectionSession


def _t(ts: float) -> str:
    return time.strftime("%d %b %Y %H:%M", time.localtime(ts))


def render_csv(session: InspectionSession) -> str:
    buf = io.StringIO()
    w = csv.writer(buf)
    w.writerow(["site", "cage", "time", "kind", "severity", "depth_m", "heading_deg", "count", "note", "snapshot"])
    for f in session.findings:
        w.writerow(
            [
                session.site,
                session.cage,
                _t(f.ts),
                f.kind,
                f.severity,
                f.depth_m,
                f.heading_deg,
                f.count,
                f.note,
                f.snapshot or "",
            ]
        )
    return buf.getvalue()


def render_html(session: InspectionSession) -> str:
    counts = session.summary()
    action = session.needs_action()
    rows = []
    for f in session.findings:
        depth = "" if f.depth_m is None else f"{f.depth_m:.1f} m"
        heading = "" if f.heading_deg is None else f"{f.heading_deg:.0f}&deg;"
        count = "" if f.count is None else str(f.count)
        img = f'<img src="{escape(f.snapshot)}" alt="">' if f.snapshot else ""
        rows.append(
            f'<tr class="{f.severity}"><td>{_t(f.ts)}</td><td>{escape(FINDING_KINDS[f.kind])}</td>'
            f"<td>{f.severity}</td><td>{depth}</td><td>{heading}</td><td>{count}</td>"
            f"<td>{escape(f.note)}</td><td>{img}</td></tr>"
        )
    summary_items = (
        "".join(f"<li>{escape(FINDING_KINDS[k])}: {n}</li>" for k, n in sorted(counts.items()))
        or "<li>No problems found</li>"
    )
    action_text = (
        f'<p class="act"><strong>Act today:</strong> {len(action)} finding(s) need attention.</p>'
        if action
        else '<p class="ok">No urgent action needed.</p>'
    )
    return f"""<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>ShireBot inspection {escape(session.site)} {escape(session.cage)}</title>
<style>
body{{font-family:system-ui,Arial,sans-serif;color:#1d2b2a;max-width:900px;margin:24px auto;padding:0 16px}}
h1{{color:#0f766e;margin-bottom:4px}} .muted{{color:#5d6b6a}} table{{border-collapse:collapse;width:100%}}
th,td{{border-bottom:1px solid #d9e2e1;padding:6px;text-align:left;vertical-align:top}} th{{background:#eef3f2}}
tr.high td:first-child{{border-left:4px solid #b91c1c}} tr.medium td:first-child{{border-left:4px solid #b45309}}
img{{max-width:160px}} .act{{color:#b91c1c}} .ok{{color:#15803d}}
</style></head><body>
<h1>ShireBot cage inspection</h1>
<p class="muted">{escape(session.site)} &middot; cage {escape(session.cage)} &middot; pilot {escape(session.operator)}
 &middot; {_t(session.started)} &middot; {session.duration_min:.0f} min
 &middot; max depth {session.max_depth_m:.1f} m</p>
{action_text}
<h2>Summary</h2><ul>{summary_items}</ul>
<p>Dead fish counted: {session.dead_fish()}</p>
<h2>Findings</h2>
<table><thead><tr><th>Time</th><th>Finding</th><th>Severity</th><th>Depth</th><th>Heading</th><th>Count</th>
<th>Note</th><th>Photo</th></tr></thead><tbody>{"".join(rows)}</tbody></table>
<p class="muted">Made with ShireOS ShireBot topside. ShireEye, Qubix Robotics.</p>
</body></html>
"""
