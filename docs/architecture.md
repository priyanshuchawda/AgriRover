# Architecture

## Goals

- Portable decision logic independent of Arduino/ESP8266 headers.
- Deterministic time: every state transition receives `nowMs` from the caller.
- One centralized safety policy and one output application path.
- No blocking waits, unbounded queues, or dynamic allocation in the core.

## Layers

```text
Local dashboard (data/) ──> Python loopback server ──> native bridge
                                                       │
                                                       v
                                                  ApiGateway
                                                       │
Sensors / Modbus / GPIO adapters ─────────────────> Rover FSM
                                                       │
                                                       v
                                               SafetySupervisor
                                                       │
                                                       v
                                                  applyOutputs()
                                                       │
                                          Motor / Pump / Servo / Buzzer
```

The local server and bridge are host-side engineering tools. Production
firmware currently uses null adapters and no actuator driver is enabled.

### 1. Core (`lib/agrirover_core`)

- `types.h` — modes, arming, autonomous states, movements, faults, telemetry.
- `config.h/.cpp` — validated configuration; every default is zero/unknown.
- `time.h` — rollover-safe bounded elapsed-time helpers with explicit active
  flags; no sentinel values.
- `interfaces.h` — narrow hardware boundaries (`ISensors`, `IMotorDriver`,
  `IPump`, `IProbeServo`, `IBuzzer`, `IWatchdog`).
- `safety.h/.cpp` — pure `SafetySupervisor::evaluate(SafetyInputs)`.
- `autonomous.h/.cpp` — deadline-driven mission controller with bounded
  duration, sample count and irrigation budget.
- `rover.h/.cpp` — non-blocking FSM. Reads one snapshot per tick, evaluates
  safety, computes irrigation and applies all outputs through one method.

### 2. API (`lib/agrirover_api`)

Bounded `key=value` command parsing, fixed-size JSON telemetry, session
records, CSRF token injection and per-client rate-limit buckets. The ESP8266
firmware does not expose this gateway yet.

### 3. Hardware adapters (`src/`, `lib/agrirover_mock/`)

Firmware adapters are null objects that perform no physical I/O and return
`false`. Mocks are deterministic and can inject sensor, actuator and network
failures. Real drivers are added only after `docs/hardware_requirements.md` is
resolved.

### 4. Simulation and local dashboard

- `simulation/main.cpp` — deterministic scenario matrix using the real core.
- `simulation/bridge.cpp` — line-oriented command bridge for the host server.
- `scripts/serve_dashboard.py` — loopback-only HTTP server, session management
  and fault injection.
- `data/` — offline mobile dashboard with hold-to-drive, validity indicators,
  mission progress, diagnostics and sample history.

## State machine

Manual modes and global safety states:

```mermaid
stateDiagram-v2
    [*] --> Fault: begin() with invalid config
    [*] --> Monitor: begin() with valid config
    Monitor --> Manual: mode-only command while disarmed
    Monitor --> Autonomous: mode-only command while disarmed
    Manual --> Fault: safety fault / estop
    Autonomous --> Fault: safety fault / estop
    Fault --> Fault: estop latched
    Fault --> Monitor: release or recover (still disarmed)
```

Autonomous progression: `Disarmed`, `Idle`, `Preflight`, `Navigating`,
`ObstacleStopped`, `Settling`, `DeployingProbe`, `WaitingForSample`,
`EvaluatingSoil`, `Irrigating`, `SoakDelay`, `RetractingProbe`,
`SampleComplete`, `MissionComplete`, `Fault`, `EmergencyStopped`.

`SampleComplete` is held for one update so dashboards and supervisors can
observe it. Probe deployment blocks movement; failed retraction is a fault.
`applyOutputs()` always forces movement to `Stopped` and pump to `false`
whenever a fault is active.

## Timing model

| Input | Owner | Purpose |
| --- | --- | --- |
| `update(nowMs)` | caller | one deterministic control tick |
| `kick(nowMs)` | caller | watchdog feeding and freeze detection |
| `millis()` | Arduino loop | supplies `nowMs` on hardware |
| scripted integers | tests/simulation | supply `nowMs` off-hardware |

All deadlines use unsigned modular arithmetic and an explicit active flag, so
timer rollover is safe within bounded sessions.

## Safety pathway

`SafetySupervisor` is pure: it never touches hardware and never mutates state.
`Rover` assembles `SafetyInputs` from the sensor snapshot, remembered timers
and link state, then applies the returned fault. See `docs/safety.md`.

## Memory and CPU discipline

- Fixed-size POD structs only in the core; no `String`, `std::vector`, `new`.
- One sensor read and one output batch per tick.
- PWM is software-generated on ESP8266; keep frequency conservative.
- `delay(10)` in `loop()` yields to the Wi-Fi stack; no blocking sensor waits.
- Static size and runtime heap are documented separately in
  `docs/memory_budget.md`.
