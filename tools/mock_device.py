#!/usr/bin/env python3
"""Serve the dashboard from web_ui.h with fake data, for working on the page
without flashing the ESP32 every time.

    python3 tools/mock_device.py            # then open http://localhost:8080/
    python3 tools/mock_device.py --fall     # start with a latched fall alert

Only uses the standard library. The JSON matches what web.cpp sends.
"""

import argparse
import json
import math
import random
import re
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse

UI = Path(__file__).resolve().parents[1] / "firmware" / "smart_health_guardian" / "web_ui.h"
FS = 100
T0 = time.time()
state = {"fall": False}


def page() -> bytes:
    m = re.search(r'R"html\((.*)\)html"', UI.read_text(encoding="utf-8"), re.S)
    return m.group(1).encode("utf-8")


def ecg_value(i: int) -> int:
    """Rough PQRST shape at ~78 bpm plus a bit of noise and wander."""
    t = (i / FS) % (60 / 78)
    v = 0.0
    v += 25 * math.exp(-((t - 0.16) / 0.025) ** 2)     # P
    v -= 30 * math.exp(-((t - 0.245) / 0.008) ** 2)    # Q
    v += 380 * math.exp(-((t - 0.26) / 0.011) ** 2)    # R
    v -= 70 * math.exp(-((t - 0.28) / 0.012) ** 2)     # S
    v += 60 * math.exp(-((t - 0.48) / 0.05) ** 2)      # T
    v += 15 * math.sin(i / FS * 0.6) + random.gauss(0, 4)
    return int(v)


def sample_count() -> int:
    return int((time.time() - T0) * FS)


def vitals(at: float):
    hr = 78 + 4 * math.sin(at / 20) + random.gauss(0, 1)
    spo2 = 97 + random.choice([0, 0, 0, -1, 1])
    temp = 33.4 + 0.3 * math.sin(at / 60)    # skin temperature on the wrist
    return hr, min(spo2, 100), temp


class Handler(BaseHTTPRequestHandler):
    def _json(self, obj):
        body = json.dumps(obj).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        url = urlparse(self.path)
        if url.path == "/":
            body = page()
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
        elif url.path == "/data":
            hr, spo2, temp = vitals(time.time())
            alerts = ["FALL"] if state["fall"] else []
            self._json({
                "hr": round(hr, 1), "hr_valid": True, "spo2": spo2, "spo2_valid": True,
                "temp": round(temp, 2), "temp_valid": True, "finger": True, "motion_ok": True,
                "roll": -6 + random.gauss(0, 0.5), "pitch": 14 + random.gauss(0, 0.5), "acc_g": 1.0,
                "fall": state["fall"], "leads_off": False, "alerts": alerts,
                "ap": False, "rssi": -58, "uptime": int(time.time() - T0),
            })
        elif url.path == "/ecg":
            since = int(parse_qs(url.query).get("since", ["0"])[0])
            now = sample_count()
            since = max(since, now - 256) if since <= now else max(0, now - 256)
            self._json({"fs": FS, "next": now, "samples": [ecg_value(i) for i in range(since, now)]})
        elif url.path == "/history":
            n = min(120, int(time.time() - T0) + 60)
            pts = [vitals(time.time() - (n - k)) for k in range(n)]
            self._json({"hr": [round(p[0]) for p in pts], "spo2": [p[1] for p in pts],
                        "temp": [round(p[2], 2) for p in pts]})
        else:
            self.send_error(404)

    def do_POST(self):
        if urlparse(self.path).path == "/ack":
            state["fall"] = False
            self.send_response(200)
            self.end_headers()
            self.wfile.write(b"ok")
        else:
            self.send_error(404)

    def log_message(self, *args):
        pass


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, default=8080)
    ap.add_argument("--fall", action="store_true")
    a = ap.parse_args()
    state["fall"] = a.fall
    print(f"mock device on http://localhost:{a.port}/")
    ThreadingHTTPServer(("", a.port), Handler).serve_forever()
