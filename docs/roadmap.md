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
- [x] Portable driver logic: L298N mapping, non-blocking ultrasonic acquisition,
      servo pulse bounds, binary actuators, battery/moisture conversions, OLED
      layout and a commissioning gate.
- [x] Bounded Modbus RTU helpers with no hardcoded register map or slave ID.
- [ ] Physical motor driver, servo, OLED, ultrasonic, RS485, pump and buzzer.
- [ ] Pin map, electrical protection and applied calibration thresholds.
- Blocked by `docs/hardware_requirements.md` unknowns.

## M3 — Autonomous operation ✅ (simulated)

- [x] Deadline-driven navigation and obstacle stop.
- [x] Stationary sampling workflow with probe interlocks and retraction fault.
- [x] Moisture hysteresis, bounded irrigation, cooldown and settling.
- [x] Mission duration, sample count and irrigation budget.
- [x] Full fault-injection scenario matrix in deterministic simulation.

## M4 — Web dashboard ✅ (host and embedded transport compiled)

- [x] Functional offline dashboard with hold-to-drive, speed, arm/disarm,
      monitor/autonomous modes, E-stop, live validity, progress, diagnostics,
      connection status, history chart, CSV control and staged setup panel.
- [x] Local loopback Python bridge with simulated fault injection.
- [x] Embedded ESP8266 HTTP server with LittleFS assets, provisioning, time
      sync, calibration staging and CSV export.
- [x] Playwright mobile, keyboard, contrast, transport and safety checks.
- [ ] WebSocket transport; current design uses bounded HTTP polling.

## M5 — Data intelligence ✅ (simulated/staging only)

- [x] Adaptive bounded irrigation and informational NPK telemetry.
- [x] Bounded sample history for the local dashboard and firmware state.
- [x] CRC-checked LittleFS sample records with rotation, write budget and CSV.
- [x] Validated, staged crop/irrigation targets; no remote actuator commissioning.

## M6 — Security and efficiency ◐

- [x] Command validation, default-off outputs and no committed secrets.
- [x] Local sessions, CSRF, rate limits and bounded bodies in the host bridge.
- [x] Device setup-key session, `HttpOnly` cookie, server-side CSRF injection,
      same-origin checks and Wi-Fi provisioning.
- [ ] Persistent audit log.
- [ ] Runtime heap measurement on hardware.

## M7 — Testing and CI ✅ (host-side)

- [x] 58 native Unity tests, including deterministic randomized invariants.
- [x] ASan/UBSan environment for Ubuntu/Fedora/WSL/CI.
- [x] Python API integration tests and 11 Playwright browser tests.
- [x] Coverage measured with gcovr across six portable modules; CI runs Ubuntu
      and Fedora host smoke jobs.
- [x] Firmware and LittleFS image builds, size comparison and separate runtime
      heap documentation.

## M8 — Physical validation ☐ / ⛔

- [ ] Owner supplies datasheets, photos and electrical ratings.
- [ ] Owner assembles and tests each subsystem independently.
- [ ] Calibration, then complete rover validation in a safe area.

## Recommended next milestone

Keep M3–M7 on mocks, native tests and compiled firmware; do not flash the
produced images. Enable M2 physical drivers only after the owner supplies the
NPK datasheet/register map, motor/pump/servo ratings, battery arrangement,
OLED details, ultrasonic model and board photo. Never flash or energize without
explicit authorization.
