"""Black-box checks for the local dashboard HTTP bridge."""

from __future__ import annotations

import json
import urllib.error
import urllib.parse
import urllib.request

import pytest


def decode(raw: str) -> dict:
    try:
        return json.loads(raw)
    except json.JSONDecodeError:
        return {"error": raw[:80]}


def call(base_url: str, path: str, method: str = "GET", body: str = "",
         cookie: str | None = None, origin: str | None = None) -> tuple[int, dict, str]:
    headers = {
        "Content-Type": "application/x-www-form-urlencoded",
        "X-Requested-With": "XMLHttpRequest",
    }
    if cookie:
        headers["Cookie"] = cookie
    if origin:
        headers["Origin"] = origin
    request = urllib.request.Request(
        f"{base_url}{path}",
        data=body.encode("utf-8") if method == "POST" else None,
        headers=headers,
        method=method,
    )
    try:
        with urllib.request.urlopen(request, timeout=5) as response:
            raw = response.read().decode("utf-8")
            return response.status, decode(raw), response.headers.get("Set-Cookie", "")
    except urllib.error.HTTPError as exc:
        raw = exc.read().decode("utf-8")
        return exc.code, decode(raw), exc.headers.get("Set-Cookie", "")


@pytest.fixture(autouse=True)
def clean_state(dashboard_server: str) -> None:
    status, _, set_cookie = call(dashboard_server, "/api/session", "POST")
    assert status == 200
    cookie = set_cookie.split(";", 1)[0]
    status, _, _ = call(
        dashboard_server, "/api/reset", "POST", cookie=cookie, origin=dashboard_server
    )
    assert status == 200


@pytest.fixture()
def session(dashboard_server: str) -> tuple[str, str]:
    status, payload, set_cookie = call(dashboard_server, "/api/session", "POST")
    assert status == 200
    assert set_cookie.startswith("agrirover_session=")
    assert "HttpOnly" in set_cookie
    assert "SameSite=Strict" in set_cookie
    return set_cookie.split(";", 1)[0], dashboard_server


def test_health_and_state_are_simulation_backed(dashboard_server: str) -> None:
    status, health, _ = call(dashboard_server, "/api/health")
    assert status == 200
    assert health == {"status": "ok", "simulation": True}

    status, state, _ = call(dashboard_server, "/api/state")
    assert status == 200
    assert state["simulation"] is True
    assert state["mode"] == "monitor"
    assert state["arming"] == "disarmed"
    assert state["fault"] == "none"
    assert isinstance(state["history"], list)
    for channel in ("moisture", "temperature", "distance", "battery", "npk"):
        assert "valid" in state[channel]
    assert state["confirmed"]["motorsStopped"] is True


def test_session_cookie_and_control_flow(session: tuple[str, str]) -> None:
    cookie, base_url = session
    origin = base_url
    command_path = "/api/command"

    status, payload, _ = call(base_url, command_path, "POST", "arm=1", origin=origin)
    assert status == 401
    assert payload["error"] == "unauthorized"

    status, payload, _ = call(
        base_url, command_path, "POST", "arm=1", cookie=cookie, origin=origin
    )
    assert status == 200
    assert payload["accepted"] is True

    status, state, _ = call(base_url, "/api/state")
    assert status == 200
    assert state["arming"] == "armed"

    status, payload, _ = call(
        base_url, command_path, "POST", "estop=1", cookie=cookie, origin=origin
    )
    assert status == 200
    assert payload["accepted"] is True

    status, state, _ = call(base_url, "/api/state")
    assert status == 200
    assert state["fault"] == "emergency_stop"
    assert state["movement"] == "stopped"
    assert state["pump"] is False


def test_scenario_injection_and_security_boundaries(session: tuple[str, str]) -> None:
    cookie, base_url = session
    origin = base_url

    status, payload, _ = call(
        base_url, "/api/scenario", "POST",
        urllib.parse.urlencode({"name": "obstacle"}), cookie, origin
    )
    assert status == 200
    assert payload["scenario"] == "obstacle"

    status, state, _ = call(base_url, "/api/state")
    assert status == 200
    assert state["distance"]["value"] < 25.0
    assert state["scenario"] == "obstacle"

    status, _, _ = call(
        base_url, "/api/command", "POST", "estop=1", cookie, "http://evil.example"
    )
    assert status == 403

    status, payload, _ = call(base_url, "/api/command", "POST", "x" * 600, cookie, origin)
    assert status == 400
    assert "error" in payload

    status, _, _ = call(base_url, "/api/missing")
    assert status == 404


def test_stop_command_and_unauthorized_reset(session: tuple[str, str]) -> None:
    cookie, base_url = session
    origin = base_url

    status, _, _ = call(base_url, "/api/reset", "POST", origin=origin)
    assert status == 401

    status, payload, _ = call(
        base_url,
        "/api/command",
        "POST",
        "mode=manual&arm=1",
        cookie,
        origin,
    )
    assert status == 200
    assert payload["accepted"] is True

    status, payload, _ = call(
        base_url,
        "/api/command",
        "POST",
        "mode=manual&movement=forward&pwm=50",
        cookie,
        origin,
    )
    assert status == 200
    status, state, _ = call(base_url, "/api/state")
    assert state["movement"] == "forward"

    status, payload, _ = call(
        base_url,
        "/api/command",
        "POST",
        "mode=manual&movement=stopped&pwm=0",
        cookie,
        origin,
    )
    assert status == 200
    status, state, _ = call(base_url, "/api/state")
    assert state["movement"] == "stopped"
    assert state["confirmed"]["motorsStopped"] is True
