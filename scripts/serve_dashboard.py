"""Local offline dashboard server backed by the native AgriRover bridge.

This server is deliberately local-only. It uses Python's standard library and
the compiled C++ simulation bridge; no cloud service, CDN or frontend package
manager is involved. It is NOT a production ESP8266 web server.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlparse

ROOT = Path(__file__).resolve().parent.parent
DATA_DIR = ROOT / "data"
COOKIE_NAME = "agrirover_session"
MAX_BODY = 512
BODY_PATTERN = re.compile(r"^[A-Za-z0-9=&._\-]*$")

BRIDGE_LOCK = threading.Lock()
BRIDGE = None
TOKEN = ""
CLOCK_START = time.monotonic()
SCENARIO = "normal"
HISTORY = []
LAST_SAMPLE_COUNT = 0
LAST_PUMP = False
LAST_FAULT = "none"
COMMAND_ID = 0

def default_sensors() -> dict:
    return {
        "moisture": {"valid": True, "value": 20.0, "timestamp": 0},
        "temperature": {"valid": True, "value": 27.4, "timestamp": 0},
        "distance": {"valid": True, "value": 86.0, "timestamp": 0},
        "battery": {"valid": True, "value": 7.8, "timestamp": 0},
        "npk": {"valid": True, "n": 42, "p": 28, "k": 65, "timestamp": 0},
    }


def default_failures() -> dict:
    return {"motor": False, "pump": False, "jam": False, "known": False}


SENSORS = default_sensors()
FAILURES = default_failures()


def now_ms() -> int:
    return int((time.monotonic() - CLOCK_START) * 1000) & 0xFFFFFFFF


def bridge_exe() -> Path:
    override = os.environ.get("AGRIBRIDGE")
    if override:
        return Path(override)
    name = "program.exe" if sys.platform.startswith("win") else "program"
    return ROOT / ".pio" / "build" / "native_bridge" / name


def read_line() -> str:
    line = BRIDGE.stdout.readline()
    if not line:
        raise RuntimeError("simulation bridge terminated unexpectedly")
    return line.strip()


def bridge_send(command: str) -> str:
    with BRIDGE_LOCK:
        BRIDGE.stdin.write(command + "\n")
        BRIDGE.stdin.flush()
        return read_line()


def start_bridge() -> None:
    global BRIDGE, TOKEN
    executable = bridge_exe()
    if not executable.exists():
        raise SystemExit(
            f"Missing {executable}. Build it first with: pio run -e native_bridge"
        )
    BRIDGE = subprocess.Popen(
        [str(executable)],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        bufsize=1,
    )
    ready = read_line()
    if ready != "READY":
        raise SystemExit(f"Bridge did not start: {ready}")
    result = bridge_send("session")
    if not result.startswith("SESSION "):
        raise SystemExit(f"Bridge did not issue a session: {result}")
    TOKEN = result.split(" ", 1)[1]


def stop_bridge() -> None:
    global BRIDGE
    if BRIDGE is None:
        return
    try:
        bridge_send("quit")
    except (RuntimeError, OSError, ValueError):
        pass
    BRIDGE.terminate()
    BRIDGE = None


def sync_simulation(now: int) -> None:
    for channel in ("moisture", "temperature", "distance", "battery"):
        item = SENSORS[channel]
        timestamp = item["timestamp"] or now
        flag = "1" if item["valid"] else "0"
        bridge_send(f"sensor {channel} {flag} {item['value']} {timestamp}")
    npk = SENSORS["npk"]
    flag = "1" if npk["valid"] else "0"
    timestamp = npk["timestamp"] or now
    bridge_send(
        f"sensor npk {flag} {npk['n']} {npk['p']} {npk['k']} {timestamp}"
    )
    bridge_send(f"time {now}")


def heartbeat(now: int) -> None:
    bridge_send("heartbeat")


def fetch_state() -> dict:
    global LAST_SAMPLE_COUNT, LAST_PUMP, LAST_FAULT
    now = now_ms()
    sync_simulation(now)
    heartbeat(now)
    line = bridge_send("state")
    if not line.startswith("STATE "):
        raise RuntimeError(f"Unexpected bridge response: {line}")
    payload = json.loads(line[6:])

    samples = int(payload.get("samples", 0))
    pump = bool(payload.get("pump", False))
    fault = str(payload.get("fault", "none"))
    if samples != LAST_SAMPLE_COUNT or pump != LAST_PUMP or fault != LAST_FAULT:
        HISTORY.append(
            {
                "timeMs": now,
                "state": payload.get("autoState"),
                "moisture": payload["moisture"]["value"]
                if payload["moisture"]["valid"]
                else None,
                "samples": samples,
                "pump": pump,
                "fault": fault,
            }
        )
        del HISTORY[:-50]
        LAST_SAMPLE_COUNT = samples
        LAST_PUMP = pump
        LAST_FAULT = fault

    payload["simulation"] = True
    payload["clockMs"] = now
    payload["scenario"] = SCENARIO
    payload["history"] = list(HISTORY)
    return payload


def next_command_id() -> int:
    global COMMAND_ID
    COMMAND_ID = (COMMAND_ID + 1) & 0xFFFFFFFF
    if COMMAND_ID == 0:
        COMMAND_ID = 1
    return COMMAND_ID


def apply_scenario(name: str) -> None:
    global SCENARIO, FAILURES
    SCENARIO = name
    FAILURES = default_failures()
    SENSORS.update(default_sensors())
    if name == "wet":
        SENSORS["moisture"]["value"] = 40.0
    elif name == "dry":
        SENSORS["moisture"]["value"] = 12.0
    elif name == "obstacle":
        SENSORS["distance"]["value"] = 10.0
    elif name == "ultrasonic_failure":
        SENSORS["distance"]["valid"] = False
    elif name == "moisture_failure":
        SENSORS["moisture"]["valid"] = False
    elif name == "npk_failure":
        SENSORS["npk"]["valid"] = False
    elif name == "stale":
        SENSORS["moisture"]["timestamp"] = 1
    elif name == "low_battery":
        SENSORS["battery"]["value"] = 5.0
    elif name == "motor_failure":
        FAILURES["motor"] = True
    elif name == "pump_failure":
        FAILURES["pump"] = True
    elif name == "probe_jam":
        FAILURES["jam"] = True
        FAILURES["known"] = True
    elif name == "reconnect":
        bridge_send("link 0")
        bridge_send("link 1")
    elif name != "normal":
        raise ValueError("unknown scenario")

    for key, enabled in FAILURES.items():
        bridge_send(f"fail {key} {1 if enabled else 0}")


def reset_simulation() -> None:
    """Restart the simulated rover for an isolated browser test."""
    global CLOCK_START, SCENARIO, HISTORY, LAST_SAMPLE_COUNT, LAST_PUMP
    global LAST_FAULT, COMMAND_ID, SENSORS, FAILURES

    stop_bridge()
    start_bridge()
    CLOCK_START = time.monotonic()
    SCENARIO = "normal"
    HISTORY = []
    LAST_SAMPLE_COUNT = 0
    LAST_PUMP = False
    LAST_FAULT = "none"
    COMMAND_ID = 0
    SENSORS = default_sensors()
    FAILURES = default_failures()


class Handler(BaseHTTPRequestHandler):
    server_version = "AgriRoverSim/1.0"

    def log_message(self, fmt: str, *args) -> None:
        return

    def end_headers(self) -> None:
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("X-Frame-Options", "DENY")
        self.send_header(
            "Content-Security-Policy",
            "default-src 'self'; script-src 'self'; style-src 'self'; img-src 'self' data:",
        )
        super().end_headers()

    def send_json(self, status: int, payload: dict, cookie: bool = False) -> None:
        body = json.dumps(payload, separators=(",", ":")).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        if cookie:
            self.send_header(
                "Set-Cookie",
                f"{COOKIE_NAME}={TOKEN}; HttpOnly; SameSite=Strict; Path=/",
            )
        self.end_headers()
        self.wfile.write(body)

    def send_file(self, relative: str, content_type: str) -> None:
        path = (DATA_DIR / relative).resolve()
        if DATA_DIR.resolve() not in path.parents or not path.is_file():
            self.send_error(404)
            return
        body = path.read_bytes()
        self.send_response(200)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.send_header(
            "Set-Cookie",
            f"{COOKIE_NAME}={TOKEN}; HttpOnly; SameSite=Strict; Path=/",
        )
        self.end_headers()
        self.wfile.write(body)

    def authenticated(self) -> bool:
        cookie = self.headers.get("Cookie", "")
        for part in cookie.split(";"):
            if part.strip().startswith(f"{COOKIE_NAME}="):
                return part.strip().split("=", 1)[1] == TOKEN
        return False

    def origin_ok(self) -> bool:
        origin = self.headers.get("Origin")
        if not origin:
            return True
        host = self.headers.get("Host", "")
        return origin in {f"http://{host}", f"https://{host}"}

    def read_body(self) -> str:
        try:
            length = int(self.headers.get("Content-Length", "0"))
        except ValueError:
            raise ValueError("invalid content length")
        if length < 0 or length > MAX_BODY:
            raise ValueError("body too large")
        raw = self.rfile.read(length).decode("utf-8", "strict")
        if not BODY_PATTERN.match(raw):
            raise ValueError("unexpected characters in body")
        return raw

    def do_GET(self) -> None:
        path = urlparse(self.path).path
        try:
            if path == "/":
                self.send_file("index.html", "text/html; charset=utf-8")
            elif path == "/style.css":
                self.send_file("style.css", "text/css; charset=utf-8")
            elif path == "/app.js":
                self.send_file("app.js", "text/javascript; charset=utf-8")
            elif path in {"/api/state", "/api/health"}:
                payload = fetch_state()
                if path == "/api/health":
                    payload = {"status": "ok", "simulation": True}
                self.send_json(200, payload)
            else:
                self.send_error(404)
        except (RuntimeError, ValueError) as exc:
            self.send_json(500, {"error": str(exc)})

    def do_POST(self) -> None:
        path = urlparse(self.path).path
        if not self.origin_ok():
            self.send_json(403, {"error": "origin rejected"})
            return
        try:
            body = self.read_body()
        except (ValueError, UnicodeDecodeError) as exc:
            self.send_json(400, {"error": str(exc)})
            return

        try:
            if path == "/api/session":
                self.send_json(
                    200,
                    {"expiresInMs": 60000, "simulation": True},
                    cookie=True,
                )
                return

            if not self.authenticated():
                self.send_json(401, {"error": "unauthorized"})
                return

            if path == "/api/reset":
                reset_simulation()
                self.send_json(
                    200,
                    {"ok": True, "scenario": SCENARIO, "simulation": True},
                    cookie=True,
                )
                return

            if path == "/api/heartbeat":
                response = bridge_send("heartbeat")
                self.send_json(
                    200, {"ok": response.startswith("RESP 200")}
                )
                return

            if path == "/api/command":
                body = f"{body}&csrf={TOKEN}" if body else f"csrf={TOKEN}"
                if "id=" not in body:
                    body = f"id={next_command_id()}&{body}"
                response = bridge_send(f"cmd {body}")
                if not response.startswith("RESP "):
                    raise RuntimeError(response)
                status = int(response.split(" ", 2)[1])
                self.send_json(status, json.loads(response.split(" ", 2)[2]))
                return

            if path == "/api/scenario":
                params = dict(
                    part.split("=", 1)
                    for part in body.split("&")
                    if part and "=" in part
                )
                apply_scenario(params.get("name", "normal"))
                self.send_json(200, {"ok": True, "scenario": SCENARIO})
                return

            self.send_json(404, {"error": "not_found"})
        except (RuntimeError, ValueError, json.JSONDecodeError) as exc:
            self.send_json(400, {"error": str(exc)})


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8000)
    args = parser.parse_args()

    start_bridge()
    server = ThreadingHTTPServer(("127.0.0.1", args.port), Handler)
    print(f"AgriRover simulation dashboard: http://127.0.0.1:{args.port}/")
    print("Simulation only. No physical GPIO is accessed.")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
        stop_bridge()


if __name__ == "__main__":
    main()
