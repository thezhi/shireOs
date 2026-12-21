# SPDX-License-Identifier: Apache-2.0
"""Small server-rendered SVG line charts: no JavaScript, light on mobile data."""

from __future__ import annotations

import math
import time
from collections.abc import Sequence
from html import escape

Point = tuple[int, float | None]


def _nice_step(span: float, target: int = 4) -> float:
    if span <= 0:
        return 1.0
    raw = span / target
    mag = 10 ** math.floor(math.log10(raw))
    for m in (1, 2, 2.5, 5, 10):
        if raw <= m * mag:
            return m * mag
    return 10 * mag


def line_chart(
    points: Sequence[Point],
    *,
    unit: str = "",
    limits: Sequence[tuple[float, str]] = (),
    width: int = 640,
    height: int = 180,
    decimals: int = 1,
    label: str = "",
) -> str:
    """An SVG line chart. Gaps (None or > 2 h apart) break the line.

    `limits` are (value, kind) pairs drawn as dashed lines, kind "warning" or "critical".
    """
    data = [(t, v) for t, v in points if v is not None and math.isfinite(v)]
    title = escape(label or "chart")
    if not data:
        return (
            f'<svg class="chart" viewBox="0 0 {width} {height}" role="img" aria-label="{title}: no data">'
            f'<text x="{width / 2}" y="{height / 2}" text-anchor="middle" class="muted">No data yet</text></svg>'
        )
    pad_l, pad_r, pad_t, pad_b = 44, 12, 10, 24
    t0, t1 = data[0][0], data[-1][0]
    if t1 == t0:
        t1 = t0 + 3600
    values = [v for _, v in data] + [lim for lim, _ in limits]
    lo, hi = min(values), max(values)
    if hi - lo < 1e-9:
        lo, hi = lo - 1, hi + 1
    step = _nice_step(hi - lo)
    lo = math.floor(lo / step) * step
    hi = math.ceil(hi / step) * step
    pw, ph = width - pad_l - pad_r, height - pad_t - pad_b

    def x(t: float) -> float:
        return pad_l + (t - t0) / (t1 - t0) * pw

    def y(v: float) -> float:
        return pad_t + (hi - v) / (hi - lo) * ph

    parts = [f'<svg class="chart" viewBox="0 0 {width} {height}" role="img" aria-label="{title}">']
    tick = lo
    while tick <= hi + step / 2:
        yy = y(tick)
        parts.append(f'<line x1="{pad_l}" x2="{width - pad_r}" y1="{yy:.1f}" y2="{yy:.1f}" class="grid"/>')
        parts.append(
            f'<text x="{pad_l - 6}" y="{yy + 4:.1f}" text-anchor="end" class="axis">'
            f"{tick:.{decimals if step < 1 else 0}f}</text>"
        )
        tick += step
    for frac in (0.0, 0.5, 1.0):
        tt = t0 + frac * (t1 - t0)
        stamp = time.strftime("%d %b %H:%M", time.gmtime(tt))
        anchor = "start" if frac == 0 else "end" if frac == 1 else "middle"
        parts.append(f'<text x="{x(tt):.1f}" y="{height - 6}" text-anchor="{anchor}" class="axis">{stamp}</text>')
    for value, kind in limits:
        yy = y(value)
        parts.append(
            f'<line x1="{pad_l}" x2="{width - pad_r}" y1="{yy:.1f}" y2="{yy:.1f}" class="limit {escape(kind)}"/>'
        )

    # Break the line at gaps longer than two hours (station asleep or offline).
    segments: list[list[tuple[int, float]]] = [[]]
    prev_t = None
    for t, v in data:
        if prev_t is not None and t - prev_t > 7200:
            segments.append([])
        segments[-1].append((t, v))
        prev_t = t
    for seg in segments:
        if len(seg) == 1:
            t, v = seg[0]
            parts.append(f'<circle cx="{x(t):.1f}" cy="{y(v):.1f}" r="2.5" class="line-dot"/>')
        elif seg:
            pts = " ".join(f"{x(t):.1f},{y(v):.1f}" for t, v in seg)
            parts.append(f'<polyline points="{pts}" class="line"/>')
    last_t, last_v = data[-1]
    parts.append(f'<circle cx="{x(last_t):.1f}" cy="{y(last_v):.1f}" r="3.5" class="line-dot"/>')
    parts.append(
        f'<text x="{width - pad_r}" y="{pad_t + 12}" text-anchor="end" class="value">'
        f"{last_v:.{decimals}f} {escape(unit)}</text>"
    )
    parts.append("</svg>")
    return "".join(parts)
