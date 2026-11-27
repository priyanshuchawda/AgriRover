# Architecture

## Goals

- Portable decision logic independent of Arduino/ESP8266 headers.
- Deterministic time: every state transition receives `nowMs` from the caller.
- One centralized safety policy and one output application path.
- No blocking waits, unbounded queues, or dynamic allocation in the core.
- Network reachability never implies actuator authority.

## Layers

```text
Local dashboard (data/)
  ├── simulation: loopback Python server ──> native bridge ──┐
  └── device: ESP8266WebServer + LittleFS ──────────────────┤
                                                              v
                                                         ApiGateway
                                                              │
                              DeviceAuth / DeviceCalibration / history CSV
                                                              │
Sensors / Modbus / GPIO adapters ───────────────────────> Rover FSM
                                                              │
                                                              v
                                                      SafetySupervisor
                                                              │
                                                              v
                                                      applyOutputs()
                                                              │
                                          Motor / Pump / Servo / Buzzer
```

The Python loopback server and bridge are host-side engineering tools. The
ESP8266 firmware now serves the same offline assets through an embedded HTTP
transport, but still uses null adapters and an invalid zeroed `Config`, so no
physical actuator is enabled.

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

### 2. API and device policy (`lib/agrirover_api`, `lib/agrirover_device`)

The API layer provides bounded `key=value` command parsing, fixed-size JSON
telemetry, session records, CSRF token injection and per-client rate-limit
buckets. The embedded firmware exposes it through `EmbeddedServer`.

The portable device layer adds:

- `DeviceAuth` — runtime setup key, constant-time key verification, Wi-Fi
  provisioning fields, wall-clock state and an always-false commissioning flag.
- `DeviceCalibration` — bounded staged values that are saved but never applied
  to the active `Rover` configuration.
- `prepareCommandBody()`, `cookieToken()` and `augmentTelemetryJson()` —
  server-side injection of monotonic command IDs and CSRF tokens, cookie
  parsing and transport/clock telemetry fields.
- `IHistorySource` — bounded history/CSV abstraction used by the firmware.

### 3. Embedded firmware (`src/`)

- `main.cpp` — Arduino entry point; zeroed config, null hardware adapters.
- `esp/embedded_server.*` — ESP8266WebServer adapter for the canonical routes,
  LittleFS dashboard assets, setup-key session gate, provisioning, time sync,
  staged calibration and CSV export.
- `esp/esp_network.*` — always-on provisioning AP plus bounded STA retry,
  link-state reporting and credential application.
- `esp/esp_persistence.*` — CRC-checked, atomic LittleFS records for auth and
  staged calibration.
- `esp/history_source.*` and `esp/esp_storage_backend.*` — telemetry sampling
  into a bounded LittleFS sample store.

The setup key gates `/api/session` and is printed once on Serial at boot. It is
never returned in HTTP responses or JSON. Session cookies are `HttpOnly`.
Command IDs and CSRF tokens are injected server-side; client JavaScript never
reads a token.

### 4. Portable hardware-independent logic (`lib/agrirover_drivers`,
`lib/agrirover_protocol`, `lib/agrirover_storage`)

- Driver logic maps caller-supplied configurations to L298N H-bridge states,
  non-blocking ultrasonic acquisition, servo pulse bounds, binary actuator
  commands, battery/moisture conversions and a bounded OLED frame.
- Modbus RTU helpers implement CRC, bounded request building, strict response
  parsing and garbage recovery. No slave ID, register address, baud rate or
  scaling coefficient is hardcoded.
- `SampleStore` stores fixed-size CRC-checked records through a caller-supplied
  backend with rotation, write budget and corrupt-slot recovery.

These libraries are hardware-independent and tested natively. They are not
connected to physical pins or final RS485 framing until hardware data is
verified.

### 5. Hardware adapters (`src/`, `lib/agrirover_mock/`)

Firmware adapters are null objects that perform no physical I/O and return
`false`. Mocks are deterministic and can inject sensor, actuator and network
failures. Real drivers are added only after `docs/hardware_requirements.md` is
resolved.

### 6. Simulation and local dashboard

- `simulation/main.cpp` — deterministic scenario matrix using the real core.
- `simulation/bridge.cpp` — line-oriented command bridge for the host server.
- `scripts/serve_dashboard.py` — loopback-only HTTP server, session management
  and fault injection.
- `data/` — one offline dashboard that detects simulation vs device transport,
  with hold-to-drive, validity indicators, mission progress, diagnostics,
  bounded history chart, CSV export and staged provisioning/calibration UI.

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

Network commands are gated before they reach `Rover`: same-origin checks on
state-changing routes, setup-key session issuance, `HttpOnly` cookie sessions,
server-side CSRF injection, strict body bounds and request IDs. A device
transport that is not commissioned disables actuator controls in the dashboard
even though telemetry remains visible.

## Memory and CPU discipline

- Fixed-size POD structs only in the core; no `String`, `std::vector`, `new`.
- One sensor read and one output batch per tick.
- PWM is software-generated on ESP8266; keep frequency conservative.
- `delay(5)` in `loop()` yields to the Wi-Fi stack; no blocking sensor waits.
- Static size and runtime heap are documented separately in
  `docs/memory_budget.md`.
