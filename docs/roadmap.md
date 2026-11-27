# Development roadmap

Status: ✅ complete · ◐ partial · ☐ not started · ⛔ blocked on hardware data

## M0 — Hardware feasibility and environment ✅

- [x] Confirmed `esp8266:esp8266:nodemcuv2` as the only firmware target.
- [x] Pinned PlatformIO, framework, toolchain, Unity, pytest, Playwright and
      gcovr versions.
- [x] Documented ESP8266 constraints and host setup for Ubuntu, Fedora, Windows
      and WSL.

## M1 — Core architecture ✅

- [x] Hardware interfaces and portable core.
- [x] Non-blocking FSM and pure safety supervisor.
- [x] Configuration validation with zeroed defaults.
- [x] Deterministic mocks and native tests.

## M2 — Hardware drivers ◐ / ⛔

- [x] Compile-only firmware skeleton with null adapters.
- [ ] Real motor driver, servo, OLED, ultrasonic, RS485, pump and buzzer.
- [ ] Pin map, electrical protection and calibration thresholds.
- Blocked by `docs/hardware_requirements.md` unknowns.

## M3 — Autonomous operation ✅ (simulated)

- [x] Deadline-driven navigation and obstacle stop.
- [x] Stationary sampling workflow with probe interlocks and retraction fault.
- [x] Moisture hysteresis, bounded irrigation, cooldown and settling.
- [x] Mission duration, sample count and irrigation budget.
- [x] Full fault-injection scenario matrix in deterministic simulation.

## M4 — Web dashboard ◐

- [x] Functional offline dashboard with hold-to-drive, speed, arm/disarm,
      monitor/autonomous modes, E-stop, live validity, progress, diagnostics,
      connection status and sample history.
- [x] Local loopback Python bridge with simulated fault injection.
- [x] Playwright mobile, keyboard and contrast checks.
- [ ] HTTP/WebSocket server on the ESP8266 device.

## M5 — Data intelligence ◐

- [x] Adaptive bounded irrigation and informational NPK telemetry.
- [x] Bounded in-memory sample history for the local dashboard.
- [ ] LittleFS persistence, CSV export and configurable crop targets.

## M6 — Security and efficiency ◐

- [x] Command validation, default-off outputs and no committed secrets.
- [x] Local sessions, CSRF, rate limits and bounded bodies in the host bridge.
- [ ] Device-side authenticated control, secure provisioning and audit log.
- [ ] Flash-write budgeting and runtime heap measurement on hardware.

## M7 — Testing and CI ✅ (host-side)

- [x] 41 native Unity tests, including deterministic randomized invariants.
- [x] ASan/UBSan environment for Ubuntu/Fedora/WSL/CI.
- [x] Python API integration tests and Playwright browser tests.
- [x] Coverage measured with gcovr; CI runs Ubuntu and Fedora host smoke jobs.
- [x] Firmware size comparison and separate runtime heap documentation.

## M8 — Physical validation ☐ / ⛔

- [ ] Owner supplies datasheets, photos and electrical ratings.
- [ ] Owner assembles and tests each subsystem independently.
- [ ] Calibration, then complete rover validation in a safe area.

## Recommended next milestone

Keep M3–M7 on mocks and CI. Enable M2 drivers only after the owner supplies the
NPK datasheet/register map, motor/pump/servo ratings, battery arrangement,
OLED details, ultrasonic model and board photo. Never flash or energize without
explicit authorization.
