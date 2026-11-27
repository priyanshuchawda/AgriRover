# Troubleshooting

## Build and test

| Symptom | Likely cause | Action |
| --- | --- | --- |
| `pio test` runs Arduino `main.cpp` and fails on `Arduino.h` | wrong environment/filter | use `pio test -e native -f test_native` |
| Native test reports `WatchdogTimeout` instead of expected sensor fault | test advanced time without `kick()` | call `rover.kick(now)` before `rover.update(now)` |
| `pio run -t exec` has no simulation source | build filter changed | confirm `build_src_filter = +<../simulation/*>` in `[env:native_sim]` |
| ESP8266 build cannot fetch platform | first-time download or offline | run once with network access; do not substitute ESP32 |
| cppcheck reports style warnings | non-blocking style findings | review and fix; do not silence safety checks |

## Runtime (simulated or future hardware)

| Symptom | Meaning | Action |
| --- | --- | --- |
| `ConfigInvalid` at startup | zeroed/calibration missing | load a validated config; never bypass `validate()` |
| All outputs OFF with `Fault` mode | safety supervisor active | read fault name in telemetry; resolve root cause |
| `EmergencyStop` persists | latched fault | call `releaseEmergencyStop()` only after physical check |
| Pump stops early | nominal duration reached or moisture target met | expected hysteresis behaviour |
| Rover never irrigates | invalid NPK/moisture, cooldown active, or low battery | inspect `telemetry.sensors` |
| Movement blocked while probe deployed | intended interlock | retract probe and confirm position feedback |

## Hardware safety reminders

- If a real board ever behaves unexpectedly, remove actuator power first.
- Do not debug motor or pump circuits with the rover on its wheels.
- Do not connect ESP8266 GPIO directly to a 5 V MAX485 logic output.
- Do not assume the two lithium-ion cells are in series.
