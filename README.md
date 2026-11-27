# AgriRover — Autonomous Precision Agriculture System

A safety-first embedded/IoT project targeting the **ESP8266 NodeMCU**. The
portable C++ core implements deterministic manual control, autonomous sampling
and irrigation, a pure safety supervisor, bounded JSON telemetry and a local
simulation dashboard. Production hardware remains **uncommissioned**.

> **Status:** core and simulation implemented; firmware compiled, never
> flashed. No motor, pump or servo has been energized. Physical validation is
> blocked until the owner supplies hardware data.

## Verification status

| Area | Status | Evidence |
| --- | --- | --- |
| Portable core, safety and command validation | Implemented | 41/41 native Unity tests pass |
| Autonomous controller | Implemented and simulated | Deterministic scenario matrix; bounded mission/sample/irrigation budgets |
| Sensor/actuator faults | Simulated | Normal, wet, dry, obstacle, disconnect, NPK failure, timeout, stale, low battery, jam, motor/pump failure, network loss, E-stop, rollover and mission timeout |
| Local API and session rules | Implemented in the host bridge | 4 Python API tests pass; sessions, CSRF, rate limits and bounded bodies |
| Offline dashboard | Functional, local-only | 5 Playwright tests pass; hold-to-drive, keyboard, mobile layout and contrast checks |
| Sanitizers | Passed on Ubuntu | 41/41 ASan+UBSan tests pass in Ubuntu 26.04 WSL; CI runs the same job |
| Coverage | Measured | 78.8% lines, 92.3% functions, 61.6% branches on Ubuntu/GCC (`gcovr`, portable core + API) |
| ESP8266 firmware skeleton | Compiled, not flashed | RAM 28,536/81,920 B (34.8%), flash 269,979/1,044,864 B (25.8%) |
| Runtime heap and peak stack | Not measured | Requires commissioned hardware |
| Physical actuator drivers | Disabled | Pin, register and electrical data unverified |
| Physical validation | Not started | No board connected or energized |

## Quick start

See [docs/host_setup.md](docs/host_setup.md) for Ubuntu, Fedora, Windows and
WSL setup. Dependencies are pinned in `requirements-test.txt` and
`platformio.ini`.

Fedora, Ubuntu, Git Bash or WSL:

```bash
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r requirements-test.txt
bash scripts/check_all.sh
bash scripts/run_asan.sh
bash scripts/run_browser_tests.sh
bash scripts/run_coverage.sh
```

Windows PowerShell:

```powershell
py -3 -m venv .venv
.\.venv\Scripts\Activate.ps1
python -m pip install -r requirements-test.txt
.\scripts\check_all.ps1
.\scripts\run_browser_tests.ps1
.\scripts\run_coverage.ps1
```

Manual commands:

```bash
pio test -e native -f test_native
pio test -e native_asan -f test_native    # GCC sanitizer runtime required
pio run -e native_sim -t exec
pio run -e native_bridge
python -m pytest tests/api -v
python -m pytest tests/browser -v
pio run -e nodemcuv2                       # compile only, never upload
cppcheck --enable=warning,style --std=c++17 lib src simulation test
```

## Repository layout

```text
src/                     Arduino entry point + safe no-op adapters
lib/agrirover_core/      Portable FSM, autonomous controller, safety, config
lib/agrirover_api/       Bounded parser, JSON, sessions, CSRF, rate limits
lib/agrirover_mock/      Deterministic hardware doubles
data/                    Offline dashboard assets
scripts/                 Cross-platform build, test and dashboard helpers
simulation/              Scenario runner and native dashboard bridge
test/test_native/        Unity tests
tests/api/               Python HTTP integration tests
tests/browser/           Playwright dashboard tests
hardware/                BOM and pin-map template (placeholders)
docs/                    Architecture, safety, setup and hardware notes
.github/workflows/       CI matrix
```

## Local dashboard

```bash
pio run -e native_bridge
python scripts/serve_dashboard.py --port 8000
```

Open `http://127.0.0.1:8000/`. It is always marked `SIMULATION ONLY`, binds to
loopback, and uses the real portable core through a native bridge. It is not a
production ESP8266 server and has no TLS or Internet exposure. See
[docs/local_dashboard.md](docs/local_dashboard.md).

## Safety model

`Rover::update()` reads one sensor snapshot, evaluates `SafetySupervisor`, and
routes every actuator change through `applyOutputs()`. Any fault forces motors
and pump OFF. Config fields default to zero and `Config::validate()` fails, so
an unconfigured board cannot move. E-stop is latched; release leaves the rover
disarmed until a fresh heartbeat, explicit arm and fresh command. See
[docs/safety.md](docs/safety.md) and [docs/architecture.md](docs/architecture.md).

## Hardware honesty

The owner's ESP8266 NodeMCU is the only target. Unknown register maps, pin
assignments, electrical ratings and calibration constants are deliberately left
blank in `docs/hardware_requirements.md` and
`hardware/pin_map.template.h`. Do not wire actuators from those templates.

## Documentation

- [Host setup: Ubuntu, Fedora, Windows](docs/host_setup.md)
- [Local dashboard](docs/local_dashboard.md)
- [Architecture](docs/architecture.md)
- [Safety rules](docs/safety.md)
- [Memory and runtime heap](docs/memory_budget.md)
- [ESP8266 feasibility](docs/hardware_feasibility.md)
- [Hardware requirements and unknowns](docs/hardware_requirements.md)
- [Calibration template](docs/calibration.md)
- [Development roadmap](docs/roadmap.md)
- [Troubleshooting](docs/troubleshooting.md)
- [Contributing](CONTRIBUTING.md)
- [Security](SECURITY.md)

## License

MIT — see [LICENSE](LICENSE).
