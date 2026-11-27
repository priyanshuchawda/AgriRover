"""Shared fixtures for the local offline dashboard tests."""

from __future__ import annotations

import os
import socket
import subprocess
import sys
import time
import urllib.error
import urllib.request
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parent.parent
SERVER = ROOT / "scripts" / "serve_dashboard.py"
DEFAULT_BRIDGE = ROOT / ".pio" / "build" / "native_bridge" / (
    "program.exe" if sys.platform.startswith("win") else "program"
)


def free_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as sock:
        sock.bind(("127.0.0.1", 0))
        return int(sock.getsockname()[1])


@pytest.fixture(scope="session")
def dashboard_server():
    port = free_port()
    env = os.environ.copy()
    if DEFAULT_BRIDGE.exists():
        env["AGRIBRIDGE"] = str(DEFAULT_BRIDGE)

    process = subprocess.Popen(
        [sys.executable, str(SERVER), "--port", str(port)],
        cwd=str(ROOT),
        env=env,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
    )
    base_url = f"http://127.0.0.1:{port}"

    deadline = time.monotonic() + 30.0
    while time.monotonic() < deadline:
        if process.poll() is not None:
            output = process.stdout.read() if process.stdout else ""
            raise RuntimeError(f"dashboard server exited: {output}")
        try:
            with urllib.request.urlopen(f"{base_url}/api/health", timeout=0.5) as response:
                if response.status == 200:
                    break
        except (urllib.error.URLError, TimeoutError):
            time.sleep(0.1)
    else:
        process.terminate()
        raise RuntimeError("dashboard server did not become ready")

    try:
        yield base_url
    finally:
        process.terminate()
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait(timeout=5)
