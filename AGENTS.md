# AGENTS.md — permanent engineering requirements

AgriRover is a college engineering project, not a toy sketch. Apply these rules
to every change without waiting to be reminded.

## Target and scope

- The controller is **ESP8266 NodeMCU (esp8266:esp8266:nodemcuv2)**. Do not
  migrate to ESP32 or ESP32-S3 unless the owner explicitly authorizes it.
- Prefer PlatformIO and Arduino-compatible C++17. Keep `lib/agrirover_core`
  free of `Arduino.h` and any board-specific header.
- The portable core is the source of truth for behaviour. Hardware adapters
  only translate between core commands and physical signals.

## Hardware uncertainty — non-negotiable

- Never invent NPK Modbus register addresses, battery chemistry layout,
  current ratings, servo torque, motor stall current, pin numbers, ultrasonic
  model details or calibration constants.
- Record unknowns in `docs/hardware_requirements.md` and ask for datasheets/
  photos. Use placeholders in `hardware/pin_map.template.h`.
- Do **not** enable physical actuator drivers, assign real pins, or finalize
  RS485 framing until the relevant electrical details are verified.
- Absence of hardware is never a reason to skip simulation or tests.

## Safety

- Motors and pump default to OFF on boot, reset, config failure, disconnect,
  invalid command, sensor timeout and every fault state.
- A centralized `SafetySupervisor` evaluates policy as a pure function; the
  `Rover` state machine applies outputs through one `applyOutputs()` path.
- Emergency stop is latched and requires explicit release.
- Probe deployment blocks movement; failed probe retraction becomes a fault.
- Pump runtime is bounded by `irrigationMaxMs` and cooldown/hysteresis.
- No unbounded loops, no blocking sensor waits, no dynamic allocation in the
  core, and no unbounded queues. Emit time into `update()`/`kick()` explicitly.

## Security

- Never commit Wi-Fi credentials, tokens, device keys or calibrated secrets.
- Validate and bound every remote command; reject unknown modes/movements.
- Local dashboard must work offline with no cloud dependency. Authentication
  must gate control endpoints before they are enabled in firmware.
- Secrets belong in ignored files (`secrets.h`, `.env`) or device storage.

## Verification and honesty

- Run `pio test -e native -f test_native` before claiming core changes work.
- Run `pio run -e native_sim -t exec` for scenario checks.
- Run `pio run -e nodemcuv2` to verify compilation. **Never flash** without
  explicit authorization.
- Distinguish: implemented, simulated, compiled, and physically verified.
  Never fabricate test results, coverage, benchmarks or hardware validation.
- Update docs in the same commit as code changes they affect.

## Workflow

- Inspect the environment first; reuse installed tools. Install only missing
  dependencies from trusted official sources.
- Make multiple small, logical commits with Conventional Commit messages.
- Do not push to a remote unless the owner asks. Do not make destructive system
  changes. Do not energize motors, pumps or servos.
