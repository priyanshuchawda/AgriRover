# Troubleshooting

## Setup across hosts

- Follow [host_setup.md](host_setup.md) first. Use the `.venv` created there so
  pinned `platformio`, `pytest`, `playwright` and `gcovr` versions are used.
- On Git Bash/WSL, call POSIX helpers with `bash scripts/<name>.sh`. On Windows
  use `.\scripts\<name>.ps1`.
- If `python` is not found in a POSIX shell, set `PYTHON` to the interpreter
  inside `.venv`.

## Build and test

| Symptom | Likely cause | Action |
| --- | --- | --- |
| `pio test` runs Arduino `main.cpp` and fails on `Arduino.h` | wrong environment/filter | use `pio test -e native -f test_native` |
| Native test reports `WatchdogTimeout` instead of expected sensor fault | test advanced time without `kick()` | call `rover.kick(now)` before `rover.update(now)` |
| `pio run -t exec` has no simulation source | build filter changed | confirm `build_src_filter = +<../simulation/main.cpp>` in `[env:native_sim]` |
| ESP8266 build cannot fetch platform | first-time download or offline | run once with network access; do not substitute ESP32 |
| cppcheck reports style warnings | non-blocking style findings | review and fix; do not silence safety checks |
| `native_asan` cannot find `libasan`/`libubsan` on Windows | MinGW GCC lacks sanitizer runtimes | run on Ubuntu/Fedora/WSL or in CI |
| `native_coverage` fails with `__gcov_init` undefined | coverage link flag missing | use the current `platformio.ini` and `scripts/native_coverage.py` |
| Dashboard tests say `Missing .../native_bridge/program.exe` | bridge not built | run `pio run -e native_bridge` or the API/browser helper script |
| Playwright cannot start Chromium | browser not installed | run `python -m playwright install --with-deps chromium` on Linux, or without `--with-deps` on Windows |

## API and dashboard

| Symptom | Meaning | Action |
| --- | --- | --- |
| Control POST returns `401 unauthorized` | no session cookie | load `/` first or call `/api/session` |
| Control POST returns `403 origin rejected` | missing/mismatched same-origin header | use the page served by the local server |
| Control POST returns `400` | bad body characters, length or command fields | use strict `key=value` fields and a strictly increasing `id` |
| Mode stays `monitor` while disarmed | movement or mission command included | send mode-only command; arming is still required for motion |
| `EmergencyStop` persists | latched fault | release, then explicitly arm and send a fresh command |
| Manual movement does not stop | hold gesture not released or heartbeat stale | release pointer/keys; check connection badge and command expiry |
| `SIMULATION ONLY` badge missing | wrong page served; device transport detected | open the loopback dashboard from `scripts/serve_dashboard.py`; on a device, see `DEVICE · UNCOMMISSIONED` |
| Device dashboard shows `DEVICE · UNCOMMISSIONED` | firmware intentionally has no commissioning setter | telemetry is valid, but actuator controls stay disabled |
| `/api/session` returns `401` on a device | wrong setup key | read the AP password/setup key once from the board's Serial console |
| CSV export says an authorized setup session is required | `/api/history.csv` returned 401 | create a session from the served dashboard; tokens stay `HttpOnly` |
| `DEVICE · COMMISSIONED` never appears | no remote commissioning path exists by design | keep actuators OFF until hardware data is verified and firmware is updated |

## Runtime (simulated or future hardware)

| Symptom | Meaning | Action |
| --- | --- | --- |
| `ConfigInvalid` at startup | zeroed/calibration missing | load a validated config; never bypass `validate()` |
| All outputs OFF with `Fault` mode | safety supervisor active | read fault name in telemetry; resolve root cause |
| Pump stops early | nominal duration reached or moisture target met | expected hysteresis behaviour |
| Rover never irrigates | invalid NPK/moisture, cooldown active, or low battery | inspect `telemetry.sensors` |
| Movement blocked while probe deployed | intended interlock | retract probe and confirm position feedback |

## Hardware safety reminders

- If a real board ever behaves unexpectedly, remove actuator power first.
- Do not debug motor or pump circuits with the rover on its wheels.
- Do not connect ESP8266 GPIO directly to a 5 V MAX485 logic output.
- Do not assume the two lithium-ion cells are in series.
- Do not flash or energize anything without explicit owner authorization.
