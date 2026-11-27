# Development roadmap

Status: ✅ complete · ◐ partial · ☐ not started · ⛔ blocked on hardware data

## M0 — Hardware feasibility and environment ✅

- [x] Inspected empty working directory and toolchain.
- [x] Verified PlatformIO 6.1.19, Arduino CLI 1.6.0, core 3.1.2, GCC 16.2,
      Python 3.13, CMake, Make, cppcheck, clang-tidy, uv, Node.
- [x] Confirmed `esp8266:esp8266:nodemcuv2` target.
- [x] Documented ESP8266 constraints in `hardware_feasibility.md`.

## M1 — Core architecture ✅

- [x] Hardware interfaces and portable core.
- [x] Non-blocking FSM and pure safety supervisor.
- [x] Configuration validation with zeroed defaults.
- [x] Deterministic mocks and native tests.

## M2 — Hardware drivers ◐ / ⛔

- [x] Compile-only firmware skeleton with null adapters.
- [ ] Real motor driver, servo, OLED, ultrasonic, RS485, pump, buzzer.
- [ ] Pin map, electrical protection and calibration thresholds.
- Blocked by `docs/hardware_requirements.md` unknowns.

## M3 — Autonomous operation ☐

- [ ] Navigation/obstacle avoidance policy.
- [ ] Stationary soil sampling workflow.
- [ ] Fault recovery and bounded retries.

## M4 — Web dashboard ◐

- [x] Static responsive offline preview in `data/`.
- [ ] HTTP API + WebSocket on device.
- [ ] Manual driving, telemetry, mode selection, settings, E-stop control.
- [ ] Playwright dashboard tests.

## M5 — Data intelligence ☐

- [ ] LittleFS history, CSV export, configurable crop targets.
- [ ] Adaptive watering duration, soil mapping, water-use estimate.

## M6 — Security and efficiency ◐

- [x] Command validation path, default-off outputs, no committed secrets.
- [ ] Local authentication, rate limiting, flash-write budgeting.

## M7 — Testing and CI ◐

- [x] Native Unity suite and GitHub Actions CI.
- [ ] Fault-injection scenarios, integration tests, browser tests, coverage.

## M8 — Physical validation ☐

- [ ] Owner assembles and tests each subsystem independently.
- [ ] Calibration, then complete rover validation in a safe area.

## Recommended next milestone

M2 hardware driver enabling **after** owner supplies NPK datasheet, motor/pump/
servo ratings, battery arrangement, OLED details and board photo. Until then,
continue M3–M5 work against mocks.
