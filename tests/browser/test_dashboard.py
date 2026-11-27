"""Browser-level checks for mobile layout, controls and accessibility."""

from __future__ import annotations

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
