# Safety rules and implementation map

`SafetySupervisor::evaluate()` returns one fault per tick. `Rover::applyOutputs()`
forces motors OFF and pump OFF whenever any fault is active. All actuator
changes go through that single path.

| Failure condition | Response | Code location |
| --- | --- | --- |
| ESP restarts with no valid config | `ConfigInvalid`, outputs OFF | `Rover::begin`, `SafetySupervisor` |
| Uncommissioned board | `NotCommissioned`, outputs OFF | `ICommissioning::actuatorsPermitted()` |
| Wi-Fi lost in manual mode | `WifiLostDuringManual`, movement stopped | `setLinkConnected`, safety rule |
| Heartbeat or command expired | `LinkTimeout`, outputs OFF | `Rover::update`, safety rule |
| Replayed, zero or non-increasing command ID | rejected, state unchanged | `Rover::submitCommand` |
| Invalid moisture/NPK reading | `InvalidSensorData`, irrigation inhibited | safety rule, `computeIrrigation` |
| Stale sensor timestamp | `InvalidSensorData`, outputs OFF | sensor acceptance path |
| Obstacle closer than configured stop distance | `ObstacleDetected`, movement stopped | safety rule |
| Front ultrasonic invalid/timeout | `UltrasonicTimeout`, movement stopped | `lastValidDistanceMs`, safety rule |
| Battery invalid or below calibrated threshold | `LowBattery`, all actuators OFF | safety rule |
| Pump exceeds `irrigationMaxMs` | `PumpOverrun`, pump forced OFF | `pumpStartMs`, safety rule |
| Probe deployed or position unknown | `ProbeDeployed` / `ProbePositionUnknown`, movement blocked | `applyOutputs` |
| Probe fails to retract by timeout | `ProbeRetractFailure`, fault latched | `probeRetractRequestedMs` |
| Actuator confirmation mismatch | `ActuatorFailure`, fault latched | `applyOutputs` |
| Firmware freeze | `WatchdogTimeout` in simulation; ESP hardware WDT fed in loop | `kick`, `EspWatchdog` |
| Emergency stop | Latched `EmergencyStop`, release required | `requestEmergencyStop`, `releaseEmergencyStop` |

## Output defaults

| Output | Boot / reset / fault value |
| --- | --- |
| Motors | `Movement::Stopped`, PWM `0` |
| Pump | `false` |
| Probe servo | retract/hold on E-stop; physical feedback still required |
| Buzzer | `true` only while a fault is active (alert, not motion) |

E-stop release leaves `Arming::Disarmed`. A fresh heartbeat, an explicit
`arm()` and a fresh strictly increasing command are required before motion.

## Autonomous limits

- Mission duration, sample count and irrigation budget are bounded.
- Watering uses moisture hysteresis, bounded deficit, cooldown and settling.
- Only the front ultrasonic channel is used. No blind reversing or turning is
  claimed safe.
- NPK readings are informational and never trigger irrigation by themselves.
- The probe must retract before pumping and before movement.

## Physical safeguards still required

- Hardware default-off output drivers with pull-downs.
- Flyback protection for inductive loads (motors, pump, servos).
- Correctly rated fuse, switch and charger for the battery arrangement.
- Limit switches or position feedback for the soil probe.
- A physical emergency-stop switch wired to disable actuator power.
- Separate power budgeting for servos and motors.

## Testing coverage

41 native Unity tests cover command replay/validation, mode-only changes while
disarmed, actuator confirmation, fault latching, watchdog ordering, link and
command expiry, rollover-safe timers, NaN/range rejection, probe interlocks,
pump overrun, retract timeout, autonomous boundaries, API rules and randomized
safety invariants. The deterministic simulation adds the full fault matrix,
including E-stop from active states, reconnection and mission timeout.
