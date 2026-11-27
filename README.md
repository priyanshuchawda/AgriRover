# AgriRover — Autonomous Precision Agriculture System

A professional, safety-first embedded/IoT project targeting the **ESP8266
NodeMCU**. The rover supports manual driving, obstacle avoidance, stationary
soil sampling, NPK/moisture monitoring, adaptive irrigation, fault detection,
data logging and an offline mobile dashboard.

> **Current phase:** M0–M1 complete, M2 scaffolded with actuators **disabled**.
> No physical hardware has been flashed, energized or validated.

## Status legend

| Area | Status | Evidence |
| --- | --- | --- |
| Portable core (FSM, safety, config) | Implemented | 12/12 native Unity tests pass |
| Deterministic mocks + simulation | Implemented and executed | `pio run -e native_sim -t exec` |
| ESP8266 firmware skeleton | Compiled, not flashed | `pio run -e nodemcuv2` — RAM 28,340/81,920 B (34.6%), flash 268,011/1,044,864 B (25.7%) |
| Physical actuator drivers | Intentionally disabled | Electrical/pin data unverified |
| Offline dashboard | Static preview only | `data/index.html` |
| Wi-Fi API/WebSocket, auth, LittleFS | Planned (M4/M6) | Not implemented |
| Physical validation | Not started | Requires owner-supplied hardware details |

## Repository layout

```
src/                     Arduino entry point + safe no-op adapters
include/                 Project-level includes (core headers live in lib/)
lib/agrirover_core/      Portable FSM, safety supervisor, config validation
lib/agrirover_mock/      Deterministic hardware doubles
data/                    Offline dashboard assets for LittleFS
test/test_native/        Unity tests (host)
simulation/              Scripted native scenario runner
hardware/                BOM, wiring templates, pin map template
docs/                    Architecture, safety, feasibility, calibration, roadmap
scripts/                 Reproducible build/validation helpers
.github/workflows/       CI
```

## Quick start (Windows PowerShell)

```powershell
# Check versions
arduino-cli version
arduino-cli core list
pio --version

# Native unit tests
pio test -e native -f test_native

# Run the deterministic simulation
pio run -e native_sim -t exec

# Compile firmware only (NO upload, NO flashing)
pio run -e nodemcuv2

# Static analysis
cppcheck --enable=warning,style --std=c++17 lib src simulation test
```

Equivalent helper scripts are in `scripts/`.

## Safety model

`Rover::update()` reads one sensor snapshot, evaluates `SafetySupervisor`, and
routes every actuator change through `applyOutputs()`. Any fault forces motors
and pump OFF. Config fields default to zero and `Config::validate()` fails, so
an unconfigured board cannot move. See `docs/safety.md` and
`docs/architecture.md`.

## Important hardware note

The owner's available controller is an ESP8266 NodeMCU; this project treats
that as final. GPIO constraints are documented in
`docs/hardware_feasibility.md`. Unknown specifications are deliberately left
blank in `docs/hardware_requirements.md` and `hardware/pin_map.template.h`.
Do not wire actuators from those templates — they are placeholders.

## Documentation

- [Architecture](docs/architecture.md)
- [Safety rules](docs/safety.md)
- [ESP8266 vs ESP32 feasibility](docs/hardware_feasibility.md)
- [Hardware requirements and unknowns](docs/hardware_requirements.md)
- [Calibration template](docs/calibration.md)
- [Development roadmap](docs/roadmap.md)
- [Contributing](CONTRIBUTING.md)
- [Security](SECURITY.md)

## License

MIT — see [LICENSE](LICENSE).
