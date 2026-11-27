"""Playwright fixtures for the offline dashboard."""

from __future__ import annotations

import urllib.request

import pytest
from playwright.sync_api import sync_playwright


@pytest.fixture()
def page(dashboard_server: str):
    session_request = urllib.request.Request(
        f"{dashboard_server}/api/session", data=b"", method="POST"
    )
    with urllib.request.urlopen(session_request, timeout=5) as response:
        cookie = response.headers["Set-Cookie"].split(";", 1)[0]
    reset_request = urllib.request.Request(
        f"{dashboard_server}/api/reset",
        data=b"",
        method="POST",
        headers={"Cookie": cookie, "Origin": dashboard_server},
    )
    with urllib.request.urlopen(reset_request, timeout=5):
        pass

    with sync_playwright() as playwright:
        browser = playwright.chromium.launch(headless=True, args=["--no-sandbox"])
        context = browser.new_context(viewport={"width": 390, "height": 844})
        browser_page = context.new_page()
        browser_page.goto(dashboard_server)
        browser_page.wait_for_selector("#status.online", timeout=15000)
        yield browser_page
        browser.close()
