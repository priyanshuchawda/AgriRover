"""Browser-level checks for mobile layout, controls and accessibility."""

from __future__ import annotations

import json

from playwright.sync_api import expect


def wait_text(page, element_id: str, value: str) -> None:
    expect(page.locator(f"#{element_id}")).to_have_text(value, timeout=10000)


def wait_contains(page, element_id: str, value: str) -> None:
    expect(page.locator(f"#{element_id}")).to_contain_text(value, timeout=10000)


def set_manual_and_arm(page) -> None:
    page.locator('[data-mode="manual"]').click()
    wait_text(page, "mode", "manual")
    page.locator("#arm").click()
    wait_text(page, "arming", "armed")


def test_simulation_badge_and_mobile_layout(page) -> None:
    expect(page.locator(".badge.sim")).to_have_text("SIMULATION ONLY")
    expect(page.locator("#auto-state")).not_to_have_text("—")
    overflow = page.evaluate(
        "document.documentElement.scrollWidth - window.innerWidth"
    )
    assert overflow <= 1, f"horizontal overflow: {overflow}px"


def test_manual_drive_releases_on_pointer_up_and_tab_hide(page) -> None:
    set_manual_and_arm(page)

    forward = page.locator('[data-move="forward"]')
    expect(forward).to_be_enabled()
    box = forward.bounding_box()
    assert box is not None
    page.mouse.move(box["x"] + box["width"] / 2, box["y"] + box["height"] / 2)
    page.mouse.down()
    wait_text(page, "movement", "forward")
    page.mouse.up()
    wait_text(page, "movement", "stopped")

    page.mouse.down()
    wait_text(page, "movement", "forward")
    page.evaluate(
        "Object.defineProperty(document, 'hidden', {value: true, configurable: true});"
        "document.dispatchEvent(new Event('visibilitychange'));"
    )
    wait_text(page, "movement", "stopped")
    page.mouse.up()


def test_emergency_stop_is_latched_and_release_disarms(page) -> None:
    set_manual_and_arm(page)

    page.locator("#estop").click()
    wait_contains(page, "fault", "emergency_stop")
    wait_text(page, "movement", "stopped")
    expect(page.locator("#pump")).to_have_text("Pump: OFF")

    page.locator("#release").click()
    wait_text(page, "arming", "disarmed")
    wait_contains(page, "fault", "none")


def test_scenario_injection_updates_sensor_validity(page) -> None:
    page.locator("#scenario").select_option("obstacle")
    page.locator("#apply-scenario").click()
    expect(page.locator("#obstacle")).to_have_class("hint warn", timeout=10000)
    assert "10.0 cm" in page.locator("#obstacle").inner_text()


def test_keyboard_focus_and_text_contrast(page) -> None:
    page.keyboard.press("Tab")
    focus = page.evaluate(
        """() => {
          const el = document.activeElement;
          const style = getComputedStyle(el);
          return {tag: el.tagName, outline: style.outlineStyle,
                  width: parseFloat(style.outlineWidth), color: style.outlineColor};
        }"""
    )
    assert focus["tag"] == "BUTTON"
    assert focus["outline"] == "solid"
    assert focus["width"] >= 2
    assert focus["color"] != "rgba(0, 0, 0, 0)"

    contrast = page.evaluate(
        """() => {
          const parse = (text) => (text.match(/\\d+(\\.\\d+)?/g) || []).map(Number);
          const lum = (rgb) => {
            const c = rgb.slice(0, 3).map((v) => {
              const x = v / 255;
              return x <= 0.03928 ? x / 12.92 : Math.pow((x + 0.055) / 1.055, 2.4);
            });
            return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
          };
          const panel = getComputedStyle(document.querySelector('.panel')).backgroundColor;
          const text = getComputedStyle(document.querySelector('.kv dd')).color;
          const a = lum(parse(panel));
          const b = lum(parse(text));
          return (Math.max(a, b) + 0.05) / (Math.min(a, b) + 0.05);
        }"""
    )
    assert contrast >= 4.5, f"contrast ratio too low: {contrast:.2f}:1"


BASE_STATE = {
    "simulation": False,
    "mode": "manual",
    "arming": "armed",
    "fault": "none",
    "autoState": "idle",
    "movement": "stopped",
    "samples": 0,
    "moisture": {"valid": True, "value": 22.5, "timestamp": 0},
    "temperature": {"valid": True, "value": 24.0, "timestamp": 0},
    "distance": {"valid": True, "value": 80.0, "timestamp": 0},
    "battery": {"valid": True, "value": 7.8, "timestamp": 0},
    "npk": {"valid": True, "n": 42, "p": 28, "k": 65, "timestamp": 0},
    "pump": False,
    "confirmed": {"motorsStopped": True, "pumpOff": True, "probeRetracted": True},
    "history": [],
    "clockMs": 1000,
    "wallClockValid": True,
    "wallClockEpochMs": 1730000000000,
    "deviceTimeMs": 4500,
    "pumpRuntimeMs": 0,
    "missionElapsedMs": 0,
    "actuatorError": "none",
    "lastCommandRejected": "none",
    "linkOk": True,
}


def device_state(
    transport: str = "device_uncommissioned",
    commissioned: bool = False,
    history: list[dict] | None = None,
) -> dict:
    payload = json.loads(json.dumps(BASE_STATE))
    payload["transport"] = transport
    payload["commissioned"] = commissioned
    if history is not None:
        payload["history"] = history
    return payload


def mock_state(page, payload: dict) -> None:
    page.route(
        "**/api/state",
        lambda route: route.fulfill(
            status=200,
            content_type="application/json",
            body=json.dumps(payload),
        ),
    )


def sample_history(count: int) -> list[dict]:
    return [
        {
            "timeMs": 1000 + index * 1000,
            "state": "idle",
            "moisture": 18 + (index % 10),
            "samples": index + 1,
            "pump": False,
            "fault": "none",
        }
        for index in range(count)
    ]


def test_device_uncommissioned_badge_and_locked_controls(page) -> None:
    mock_state(page, device_state())

    expect(page.locator("#transport-badge")).to_have_text(
        "DEVICE · UNCOMMISSIONED", timeout=10000
    )
    expect(page.locator("#actuator-lock")).to_be_visible()
    expect(page.locator("#diag-commissioning")).to_have_text("Uncommissioned")
    expect(page.locator("#diag-clock")).to_contain_text("valid")

    for selector in ('[data-mode="manual"]', "#arm", "#disarm", "#start-mission",
                     '[data-move="forward"]', '[data-move="left"]',
                     '[data-move="right"]', '[data-move="reverse"]', "#speed"):
        expect(page.locator(selector)).to_be_disabled()

    # Safety paths must never be locked out.
    expect(page.locator("#estop")).to_be_enabled()
    expect(page.locator("#release")).to_be_enabled()
    expect(page.locator('[data-move="stop"]')).to_be_enabled()

    assert page.locator("#provision-submit").evaluate("(node) => !node.hidden")
    assert page.locator("#time-submit").evaluate("(node) => !node.hidden")
    page.locator("#provision-panel").evaluate("(node) => { node.open = true; }")
    expect(page.locator("#provision-submit")).to_be_visible()
    expect(page.locator("#time-submit")).to_be_visible()
    wait_contains(page, "setup-status", "No setup action taken.")


def test_device_session_key_submission(page) -> None:
    mock_state(page, device_state())
    key = "0123456789abcdef0123456789abcdef"

    def fulfill_session(route) -> None:
        assert route.request.post_data == f"key={key}"
        route.fulfill(
            status=200,
            content_type="application/json",
            body='{"expiresInMs":60000}',
        )

    page.route("**/api/session", fulfill_session)
    page.locator("#provision-panel").evaluate("(node) => { node.open = true; }")
    expect(page.locator("#session-group")).to_be_visible(timeout=10000)
    expect(page.locator("#session-submit")).to_be_visible(timeout=10000)

    page.locator("#session-key").fill(key)
    page.locator("#session-submit").click()
    wait_contains(page, "setup-status", "authorized")
    expect(page.locator("#session-key")).to_have_value("")


def test_device_commissioned_badge_enables_controls(page) -> None:
    mock_state(page, device_state("device_commissioned", True))

    expect(page.locator("#transport-badge")).to_have_text(
        "DEVICE · COMMISSIONED", timeout=10000
    )
    expect(page.locator("#actuator-lock")).not_to_be_visible()
    expect(page.locator("#diag-commissioning")).to_have_text("Commissioned")
    expect(page.locator('[data-mode="manual"]')).to_be_enabled()
    expect(page.locator("#arm")).to_be_enabled()
    expect(page.locator('[data-move="forward"]')).to_be_enabled()


def test_history_chart_and_csv_fallback(page) -> None:
    expect(page.locator("#history-chart")).to_be_attached()
    expect(page.locator("#export-csv")).to_be_attached()

    mock_state(page, device_state(history=sample_history(3)))
    expect(page.locator("#transport-badge")).to_contain_text("DEVICE", timeout=10000)
    wait_contains(page, "history-summary", "3 samples shown")
    points = page.locator("#chart-moisture").get_attribute("points")
    assert points is not None and len(points.split()) == 3

    # The simulation server has no CSV endpoint; report a fallback, never a token.
    expect(page.locator("#export-csv")).to_be_disabled(timeout=10000)
    wait_contains(page, "csv-status", "unavailable")


def test_history_chart_bounds_to_fifty_points(page) -> None:
    mock_state(page, device_state(history=sample_history(80)))

    wait_contains(page, "history-summary", "50 samples shown")
    points = page.locator("#chart-samples").get_attribute("points")
    assert points is not None and len(points.split()) == 50
    assert page.locator("#history tr").count() == 50


def test_csv_export_enabled_when_endpoint_exists(page) -> None:
    mock_state(page, device_state("device_commissioned", True, history=sample_history(2)))
    page.route(
        "**/api/history.csv",
        lambda route: route.fulfill(
            status=200,
            content_type="text/csv",
            body="timeMs,moisture,samples\n1000,22.5,1\n",
        ),
    )
    page.reload()
    expect(page.locator("#status.online")).to_be_visible(timeout=15000)

    expect(page.locator("#export-csv")).to_be_enabled(timeout=10000)
    wait_contains(page, "csv-status", "ready")
    with page.expect_download() as download_info:
        page.locator("#export-csv").click()
    assert download_info.value.suggested_filename == "agrirover-history.csv"
