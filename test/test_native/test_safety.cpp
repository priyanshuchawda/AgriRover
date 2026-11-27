#include <limits>

#include "fixture.h"

using namespace testkit;

namespace {

int I(FaultCode fault) { return static_cast<int>(fault); }
int I(Arming arming) { return static_cast<int>(arming); }
int I(CommandResult result) { return static_cast<int>(result); }
int I(Movement movement) { return static_cast<int>(movement); }

Command moveCommand(uint32_t id, Movement movement, uint8_t pwm = 80) {
  Command cmd = command(id);
  cmd.movement = movement;
  cmd.pwm = pwm;
  return cmd;
}

}  // namespace

void test_uncommissioned_board_never_actuates(void) {
  Config config = validConfig();
  MockSensors sensors;
  MockMotorDriver motors;
  MockPump pump;
  MockProbeServo probe;
  MockBuzzer buzzer;
  MockWatchdog watchdog;
  MockCommissioning commissioning;
  commissioning.permitted = false;
  Rover rover(config, sensors, motors, pump, probe, buzzer, watchdog,
              commissioning);

  TEST_ASSERT_FALSE(rover.begin(0));
  TEST_ASSERT_EQUAL_INT(I(FaultCode::NotCommissioned),
                        I(rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped), I(motors.movement));
  TEST_ASSERT_FALSE(pump.state);
  TEST_ASSERT_TRUE(rover.telemetry().confirmed.allSafe());
}

void test_estop_release_stays_disarmed_until_fresh_command(void) {
  Fixture f;
  f.arm();
  TEST_ASSERT_EQUAL_INT(
      I(CommandResult::Accepted),
      I(f.rover.submitCommand(moveCommand(2, Movement::Forward), 10)));
  f.rover.kick(10);
  f.rover.update(10);
  TEST_ASSERT_EQUAL_INT(I(Movement::Forward), I(f.motors.movement));

  f.rover.requestEmergencyStop(10);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::EmergencyStop),
                        I(f.rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped), I(f.motors.movement));
  TEST_ASSERT_FALSE(f.pump.state);

  f.rover.releaseEmergencyStop(20);
  TEST_ASSERT_EQUAL_INT(I(Arming::Disarmed), I(f.rover.telemetry().arming));
  f.rover.kick(30);
  f.rover.update(30);
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped), I(f.motors.movement));

  f.arm();
  f.rover.kick(40);
  f.rover.update(40);
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped), I(f.motors.movement));

  TEST_ASSERT_EQUAL_INT(
      I(CommandResult::Accepted),
      I(f.rover.submitCommand(moveCommand(3, Movement::Forward), 40)));
  f.rover.kick(50);
  f.rover.update(50);
  TEST_ASSERT_EQUAL_INT(I(Movement::Forward), I(f.motors.movement));
}

void test_unknown_probe_position_blocks_movement(void) {
  Fixture f;
  f.arm();
  TEST_ASSERT_EQUAL_INT(
      I(CommandResult::Accepted),
      I(f.rover.submitCommand(moveCommand(2, Movement::Forward), 10)));
  f.rover.kick(10);
  f.rover.update(10);
  TEST_ASSERT_EQUAL_INT(I(Movement::Forward), I(f.motors.movement));

  f.probe.known = false;
  f.rover.kick(20);
  f.rover.update(20);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::ProbePositionUnknown),
                        I(f.rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped), I(f.motors.movement));
}

void test_confirmed_probe_deployment_blocks_movement(void) {
  Fixture f;
  f.arm();
  f.probe.deployed = true;
  f.probe.known = true;

  TEST_ASSERT_EQUAL_INT(
      I(CommandResult::Blocked),
      I(f.rover.submitCommand(moveCommand(2, Movement::Forward), 10)));
  f.rover.kick(10);
  f.rover.update(10);
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped), I(f.motors.movement));
}

void test_conflicting_commands_are_rejected(void) {
  Fixture f;
  f.arm();
  Command cmd = moveCommand(2, Movement::Forward);
  cmd.probeDeploy = true;
  TEST_ASSERT_EQUAL_INT(I(CommandResult::Blocked),
                        I(f.rover.submitCommand(cmd, 10)));
  TEST_ASSERT_EQUAL_INT(I(FaultCode::ActuatorConflict),
                        I(f.rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped), I(f.motors.movement));

  SafetySupervisor supervisor(f.config);
  SafetyInputs inputs = baseSafetyInputs(f.config);
  inputs.requested.pump = true;
  inputs.requested.movement = Movement::Forward;
  TEST_ASSERT_EQUAL_INT(I(FaultCode::ActuatorConflict),
                        I(supervisor.evaluate(inputs)));
}

void test_actuator_failure_latches_and_reports_unconfirmed_state(void) {
  Fixture f;
  f.arm();
  f.motors.forceFailure = true;
  f.motors.movement = Movement::Forward;

  TEST_ASSERT_EQUAL_INT(
      I(CommandResult::Accepted),
      I(f.rover.submitCommand(moveCommand(2, Movement::Forward), 10)));
  f.rover.kick(10);
  f.rover.update(10);

  TEST_ASSERT_EQUAL_INT(I(FaultCode::ActuatorFailure),
                        I(f.rover.telemetry().fault));
  TEST_ASSERT_TRUE(f.rover.telemetry().faultLatched);
  TEST_ASSERT_TRUE(f.rover.telemetry().actuatorError);
  TEST_ASSERT_FALSE(f.rover.telemetry().confirmed.allSafe());
}

void test_fault_does_not_auto_clear_and_recovery_disarms(void) {
  Fixture f;
  f.arm();
  f.sensors.next.battery.value = 5.0f;
  f.rover.kick(10);
  f.rover.update(10);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::LowBattery),
                        I(f.rover.telemetry().fault));

  f.sensors.next = healthy(10);
  f.rover.kick(20);
  f.rover.update(20);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::LowBattery),
                        I(f.rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped), I(f.motors.movement));

  f.rover.recover(20);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::None), I(f.rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(I(Arming::Disarmed), I(f.rover.telemetry().arming));
  f.rover.kick(30);
  f.rover.update(30);
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped), I(f.motors.movement));
}

void test_command_and_heartbeat_expire(void) {
  Fixture f;
  f.arm();
  TEST_ASSERT_EQUAL_INT(
      I(CommandResult::Accepted),
      I(f.rover.submitCommand(moveCommand(2, Movement::Forward), 10)));
  f.rover.kick(10);
  f.rover.update(10);
  TEST_ASSERT_EQUAL_INT(I(Movement::Forward), I(f.motors.movement));

  // No heartbeat is supplied; the pending command and link both expire.
  f.rover.kick(1200);
  f.rover.update(1200);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::LinkTimeout),
                        I(f.rover.telemetry().fault));
  TEST_ASSERT_FALSE(f.rover.telemetry().heartbeatCurrent);
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped), I(f.motors.movement));
}

void test_replay_and_invalid_commands_rejected(void) {
  Fixture f;
  f.arm();
  TEST_ASSERT_EQUAL_INT(
      I(CommandResult::Accepted),
      I(f.rover.submitCommand(moveCommand(2, Movement::Forward), 10)));
  TEST_ASSERT_EQUAL_INT(
      I(CommandResult::Rejected),
      I(f.rover.submitCommand(moveCommand(2, Movement::Forward), 20)));
  TEST_ASSERT_EQUAL_INT(
      I(CommandResult::Rejected),
      I(f.rover.submitCommand(moveCommand(1, Movement::Forward), 20)));
  TEST_ASSERT_EQUAL_INT(
      I(CommandResult::Rejected),
      I(f.rover.submitCommand(moveCommand(3, Movement::Forward, 200), 20)));

  Command invalid = moveCommand(4, Movement::Forward);
  invalid.movement = static_cast<Movement>(99);
  TEST_ASSERT_EQUAL_INT(I(CommandResult::Rejected),
                        I(f.rover.submitCommand(invalid, 20)));

  Command invalidMode = command(5, static_cast<Mode>(99));
  TEST_ASSERT_EQUAL_INT(I(CommandResult::Rejected),
                        I(f.rover.submitCommand(invalidMode, 20)));
}

void test_retract_timeout_unknown_position(void) {
  Fixture f;
  f.arm();

  f.probe.deployed = true;
  f.probe.known = false;
  f.sensors.next = healthy(20);
  f.rover.kick(20);
  f.rover.update(20);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::None), I(f.rover.telemetry().fault));

  f.sensors.next = healthy(1200);
  f.rover.kick(1200);
  f.rover.update(1200);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::ProbeRetractFailure),
                        I(f.rover.telemetry().fault));
}

void test_retract_timeout_still_deployed(void) {
  Fixture f;
  f.arm();
  f.probe.deployed = true;
  f.probe.known = true;
  f.probe.jammed = true;
  f.sensors.next = healthy(20);
  f.rover.kick(20);
  f.rover.update(20);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::None), I(f.rover.telemetry().fault));

  f.sensors.next = healthy(1200);
  f.rover.kick(1200);
  f.rover.update(1200);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::ProbeRetractFailure),
                        I(f.rover.telemetry().fault));
}

void test_sensor_timestamp_is_preserved_and_staleness_detected(void) {
  Fixture f;
  f.sensors.next = healthy(2000);
  f.sensors.next.moisture.timestampMs = 0;  // stale moisture only
  f.rover.setHeartbeat(2000);
  f.rover.kick(2000);
  f.rover.update(2000);
  TEST_ASSERT_EQUAL_UINT32(0, f.rover.telemetry().sensors.moisture.timestampMs);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::InvalidSensorData),
                        I(f.rover.telemetry().fault));
}

void test_nonfinite_and_out_of_range_readings_rejected(void) {
  Config config = validConfig();
  SafetySupervisor supervisor(config);

  SafetyInputs inputs = baseSafetyInputs(config);
  inputs.sensors.moisture.value = std::numeric_limits<float>::quiet_NaN();
  TEST_ASSERT_EQUAL_INT(I(FaultCode::InvalidSensorData),
                        I(supervisor.evaluate(inputs)));

  inputs = baseSafetyInputs(config);
  inputs.sensors.moisture.value = std::numeric_limits<float>::infinity();
  TEST_ASSERT_EQUAL_INT(I(FaultCode::InvalidSensorData),
                        I(supervisor.evaluate(inputs)));

  inputs = baseSafetyInputs(config);
  inputs.sensors.distance.value = -1.0f;
  TEST_ASSERT_EQUAL_INT(I(FaultCode::UltrasonicTimeout),
                        I(supervisor.evaluate(inputs)));

  inputs = baseSafetyInputs(config);
  inputs.sensors.battery.value = std::numeric_limits<float>::infinity();
  TEST_ASSERT_EQUAL_INT(I(FaultCode::LowBattery),
                        I(supervisor.evaluate(inputs)));

  inputs = baseSafetyInputs(config);
  inputs.sensors.moisture.value = 101.0f;
  TEST_ASSERT_EQUAL_INT(I(FaultCode::InvalidSensorData),
                        I(supervisor.evaluate(inputs)));
}

void test_timer_rollover_is_safe(void) {
  Timer timer;
  timer.arm(0xFFFFFFF0u);
  uint32_t age = 0;
  TEST_ASSERT_TRUE(elapsedSince(10u, timer, age));
  TEST_ASSERT_EQUAL_UINT32(26u, age);

  Config config = validConfig();
  MockSensors sensors;
  MockMotorDriver motors;
  MockPump pump;
  MockProbeServo probe;
  MockBuzzer buzzer;
  MockWatchdog watchdog;
  MockCommissioning commissioning;
  Rover rover(config, sensors, motors, pump, probe, buzzer, watchdog,
              commissioning);
  sensors.next = healthy(0xFFFFFFF0u);
  TEST_ASSERT_TRUE(rover.begin(0xFFFFFFF0u));
  rover.setLinkConnected(true, 0xFFFFFFF0u);
  rover.setHeartbeat(0xFFFFFFF0u);
  rover.kick(0xFFFFFFF0u);
  rover.update(0xFFFFFFF0u);
  rover.arm(0xFFFFFFF0u);
  TEST_ASSERT_EQUAL_INT(
      I(CommandResult::Accepted),
      I(rover.submitCommand(moveCommand(2, Movement::Forward), 0xFFFFFFF0u)));
  rover.kick(10u);
  rover.update(10u);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::None), I(rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(I(Movement::Forward), I(motors.movement));
}

void test_mode_transition_clears_pending_movement(void) {
  Fixture f;
  f.arm();
  TEST_ASSERT_EQUAL_INT(
      I(CommandResult::Accepted),
      I(f.rover.submitCommand(moveCommand(2, Movement::Forward), 10)));
  f.rover.kick(10);
  f.rover.update(10);
  TEST_ASSERT_EQUAL_INT(I(Movement::Forward), I(f.motors.movement));

  TEST_ASSERT_EQUAL_INT(I(CommandResult::Accepted),
                        I(f.rover.submitCommand(command(3, Mode::Monitor), 20)));
  f.rover.kick(20);
  f.rover.update(20);
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped), I(f.motors.movement));
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped),
                        I(f.rover.telemetry().requested.movement));
}

void test_watchdog_supervision_precedes_link_failure(void) {
  Fixture f;
  f.rover.update(1500);  // no kick() after begin/fixture kick at 0
  TEST_ASSERT_EQUAL_INT(I(FaultCode::WatchdogTimeout),
                        I(f.rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped), I(f.motors.movement));
}

void test_estop_holds_servo_instead_of_retracting(void) {
  Fixture f;
  f.arm();
  f.probe.deployed = true;
  f.probe.known = true;
  const uint32_t holdsBefore = f.probe.holdCalls;

  f.rover.requestEmergencyStop(10);
  TEST_ASSERT_TRUE(f.probe.holdCalls > holdsBefore);
  TEST_ASSERT_TRUE(f.probe.deployed);
  TEST_ASSERT_TRUE(f.rover.telemetry().commanded.probeDeploy);
}
