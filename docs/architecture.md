# Architecture

## Goals

- Portable decision logic independent of Arduino/ESP8266 headers.
- Deterministic time: every state transition receives `nowMs` from the caller.
- One centralized safety policy and one output application path.
- No blocking waits, unbounded queues, or dynamic allocation in the core.

## Layers

```
Dashboard (data/)  ---->  [future] HTTP/WebSocket API  ---->  Rover FSM
                                                              |
Sensors / Modbus / GPIO adapters ---------------------------->|
                                                              v
                                                      SafetySupervisor
                                                              |
                                                              v
                                                       applyOutputs()
                                                              |
                                                  Motor / Pump / Servo / Buzzer
```

### 1. Core (`lib/agrirover_core`)

- `types.h` — modes, movements, faults, sensor snapshot, telemetry.
- `config.h/.cpp` — validated configuration; every default is zero/unknown.
- `time.h` — timer sentinels and bounded elapsed-time helpers.
- `interfaces.h` — narrow hardware boundaries (`ISensors`, `IMotorDriver`,
  `IPump`, `IProbeServo`, `IBuzzer`, `IWatchdog`).
- `safety.h/.cpp` — pure `SafetySupervisor::evaluate(SafetyInputs)`.
- `rover.h/.cpp` — non-blocking FSM. Reads one snapshot per tick, evaluates
  safety, computes irrigation, then applies all outputs through one method.

### 2. Hardware adapters (`src/` for firmware, `lib/agrirover_mock` for tests)

Firmware adapters are intentionally null objects that perform no physical I/O
and return `false`. Real drivers are added only after
`docs/hardware_requirements.md` is resolved.

### 3. Simulation (`simulation/main.cpp`)

A native executable that drives the real core with mocks through scripted
scenarios: manual drive, autonomous irrigation, sensor timeout, emergency
stop. No network or hardware is involved.

### 4. Dashboard (`data/`)

Offline responsive HTML/CSS/JS served from the rover in a later milestone.
Current files are a clearly labelled static preview; no endpoints are called.

## State machine

```mermaid
stateDiagram-v2
    [*] --> Fault: begin() with invalid config
    [*] --> Monitor: begin() with valid config
    Monitor --> Manual: setMode(Manual)
    Monitor --> Autonomous: setMode(Autonomous)
    Manual --> Fault: safety fault / estop
    Autonomous --> Fault: safety fault / estop
    Fault --> Fault: estop latched
    Fault --> Monitor: clearFault() after release
```

`Fault` is a mode, not a place to hide logic: `applyOutputs()` always forces
movement to `Stopped` and pump to `false` whenever a fault is active.

## Timing model

| Input | Owner | Purpose |
| --- | --- | --- |
| `update(nowMs)` | caller | one deterministic control tick |
| `kick(nowMs)` | caller | watchdog feeding and freeze detection |
| `millis()` | Arduino loop | supplies `nowMs` on hardware |
| scripted integers | tests/simulation | supply `nowMs` off-hardware |

Wrapping `millis()` is not handled inside a single bounded session; document
and address before long-running deployments.

## Safety pathway

`SafetySupervisor` is pure: it never touches hardware and never mutates state.
`Rover` assembles `SafetyInputs` from the sensor snapshot, remembered timers
and link state, then applies the returned fault. This makes every rule
testable without a board. See `docs/safety.md`.

## Memory and CPU discipline

- Fixed-size POD structs only in the core; no `String`, `std::vector`, `new`.
- One sensor read and one output batch per tick.
- PWM is software-generated on ESP8266; keep frequency conservative and avoid
  several high-frequency channels (see `docs/hardware_feasibility.md`).
- `delay(10)` in `loop()` yields to the Wi-Fi stack; no blocking sensor waits.
