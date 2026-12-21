# SPDX-License-Identifier: Apache-2.0
"""ShireCam video helpers.

The ShireBot companion computer streams H.264 over RTP/UDP to the topside on
port 5600, the ArduSub default. These helpers build GStreamer pipelines; run
them with gst-launch-1.0 or pass them to OpenCV built with GStreamer.
"""

from __future__ import annotations

import time
from pathlib import Path

DEFAULT_PORT = 5600


def _rtp_source(port: int) -> str:
    return (
        f'udpsrc port={int(port)} caps="application/x-rtp, media=video, clock-rate=90000, '
        f'encoding-name=H264" ! rtph264depay ! h264parse'
    )


def view_pipeline(port: int = DEFAULT_PORT) -> str:
    """Live view with low latency."""
    return f"{_rtp_source(port)} ! avdec_h264 ! videoconvert ! autovideosink sync=false"


def record_pipeline(path: str | Path, port: int = DEFAULT_PORT) -> str:
    """Save the stream to an MP4 file without re-encoding (stop with Ctrl+C, -e flag)."""
    return f"{_rtp_source(port)} ! mp4mux ! filesink location={Path(path).as_posix()}"


def opencv_pipeline(port: int = DEFAULT_PORT) -> str:
    """For cv2.VideoCapture(pipeline, cv2.CAP_GSTREAMER), to grab snapshots."""
    return f"{_rtp_source(port)} ! avdec_h264 ! videoconvert ! video/x-raw,format=BGR ! appsink drop=1"


def snapshot_name(site: str, cage: str, when: float | None = None) -> str:
    stamp = time.strftime("%Y%m%d-%H%M%S", time.localtime(when if when is not None else time.time()))
    safe = "".join(c if c.isalnum() or c in "-_" else "-" for c in f"{site}-{cage}")
    return f"{safe}-{stamp}.jpg"
