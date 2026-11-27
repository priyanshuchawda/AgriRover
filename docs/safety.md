# Safety rules and implementation map

`SafetySupervisor::evaluate()` returns one fault per tick. `Rover::applyOutputs()`
forces motors OFF and pump OFF whenever any fault is active.

| Failure condition | Firmware response | Code location |
| --- | --- | --- |
| ESP restarts with no valid config | `ConfigInvalid`, outputs OFF | `Rover::begin`, `SafetySupervisor` |
| Wi-Fi lost in manual mode | `WifiLostDuringManual`, movement stopped | `setLinkConnected`, safety rule |
| Invalid moisture/NPK reading | `InvalidSensorData`, irrigation inhibited | safety rule, `computeIrrigation` |
| Obstacle closer than configured stop distance | `ObstacleDetected`, movement stopped | safety rule |
| Ultrasonic invalid/timeout | `UltrasonicTimeout`, movement stopped | `lastValidDistanceMs`, safety rule |
| Battery invalid or below calibrated threshold | `LowBattery`, all actuators OFF | safety rule |
| Pump exceeds `irrigationMaxMs` | `PumpOverrun`, pump forced OFF | `pumpStartMs`, safety rule |
| Probe deployed | `ProbeDeployed`, movement blocked | `probe_.isDeployed()`, `applyOutputs` |
| Probe fails to retract by timeout | `ProbeRetractFailure` | `probeRetractRequestedMs` |
| Invalid remote command | Rejected, state unchanged | `setMode`, `setDesiredMovement` |
| Emergency stop | Latched `EmergencyStop`, release required | `requestEmergencyStop`, `releaseEmergencyStop` |
| Firmware freeze | `WatchdogTimeout` in simulation; ESP hardware WDT fed in loop | `kick`, `EspWatchdog` |

## Output defaults

| Output | Boot / reset / fault value |
| --- | --- |
| Motors | `Movement::Stopped`, PWM `0` |
| Pump | `false` |
| Probe servo | `false` (retract command; physical feedback still required) |
| Buzzer | `true` only while a fault is active (alert, not motion) |

## Physical safeguards still required

These cannot be solved in firmware alone:

- Hardware default-off output drivers with pull-downs.
- Flyback protection for inductive loads (motors, pump, servos).
- Correctly rated fuse, switch and charger for the battery arrangement.
- Limit switches or position feedback for the soil probe.
- A physical emergency-stop switch wired to disable actuator power.
- Separate power budgeting for servos and motors.

## Testing coverage

Native tests cover: invalid config, safe startup, emergency stop latch,
invalid readings, probe interlock, low battery, pump overrun, ultrasonic
timeout, watchdog timeout, Wi-Fi loss, probe retract failure, irrigation
hysteresis/cooldown. See `test/test_native/test_core.cpp`.
