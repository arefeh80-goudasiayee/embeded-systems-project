"""Narrow HTTP ingress for the Wokwi demo; expose this port, never the dashboard."""
from __future__ import annotations

import json
import os
import hmac
import time
import threading
import urllib.error
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

LOCAL_API = "http://127.0.0.1:8000/api/readings"
DEVICE_KEY = os.environ.get("VITAL_DEVICE_KEY", "")
# Wokwi source is public. This identifier is not a secret or a production credential.
WOKWI_DEMO_KEY = "wokwi-demo-p001"
MAX_BODY = 2048
_rate_lock = threading.Lock()
_last_write = 0.0


class Handler(BaseHTTPRequestHandler):
    server_version = "VitalDemoIngress/1.0"

    def do_GET(self) -> None:
        self.send_error(404)

    def do_POST(self) -> None:
        global _last_write
        if self.path != "/ingest":
            self.send_error(404)
            return
        supplied = self.headers.get("X-Device-Key", "")
        if not (hmac.compare_digest(supplied, WOKWI_DEMO_KEY) or
                (DEVICE_KEY and hmac.compare_digest(supplied, DEVICE_KEY))):
            self.send_error(401)
            return
        try:
            length = int(self.headers.get("Content-Length", "0"))
            if not 1 <= length <= MAX_BODY:
                self.send_error(413)
                return
            data = self.rfile.read(length)
            payload = json.loads(data)
            fields = ("temperature_c", "heart_rate", "spo2_percent", "respiration_bpm", "status")
            if not isinstance(payload, dict) or any(k not in payload for k in fields):
                self.send_error(400, "invalid reading")
                return
            # This public demo endpoint accepts only synthetic readings for one demo patient.
            payload = {k: payload[k] for k in fields}
            payload["patient_id"] = "P001-WOKWI-DEMO"
            data = json.dumps(payload).encode("utf-8")
            with _rate_lock:
                now = time.monotonic()
                if now - _last_write < 0.4:
                    self.send_error(429)
                    return
                _last_write = now
            request = urllib.request.Request(
                LOCAL_API, data=data, method="POST",
                headers={"Content-Type": "application/json"},
            )
            with urllib.request.urlopen(request, timeout=3) as response:
                result = response.read()
                self.send_response(response.status)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(result)))
                self.end_headers()
                self.wfile.write(result)
        except (ValueError, json.JSONDecodeError):
            self.send_error(400, "invalid JSON")
        except urllib.error.URLError:
            self.send_error(502, "local dashboard API unavailable")

    def log_message(self, fmt: str, *args: object) -> None:
        print("ingress:", fmt % args)


if __name__ == "__main__":
    if not DEVICE_KEY:
        raise SystemExit("Set VITAL_DEVICE_KEY before starting this ingress.")
    print("Wokwi ingest only: http://127.0.0.1:8001/ingest")
    ThreadingHTTPServer(("127.0.0.1", 8001), Handler).serve_forever()
