#include "fixture.h"

using namespace testkit;

namespace {

int I(FaultCode fault) { return static_cast<int>(fault); }
int I(Arming arming) { return static_cast<int>(arming); }
int I(CommandResult result) { return static_cast<int>(result); }
int I(Movement movement) { return static_cast<int>(movement); }

Command move(uint32_t id, Movement movementValue, uint8_t pwm = 80) {
  Command cmd = command(id);
  cmd.movement = movementValue;
  cmd.pwm = pwm;
  return cmd;
}

void tick(Fixture& f, uint32_t now) {
  f.rover.kick(now);
  f.rover.update(now);
}

}  // namespace

void test_config_validation_rejects_uncalibrated_values(void) {
  Config config;
  TEST_ASSERT_FALSE(config.validate());

  config = validConfig();
  TEST_ASSERT_TRUE(config.validate());

  config.lowBatteryV = 0.0f;
  TEST_ASSERT_FALSE(config.validate());

  config = validConfig();
  config.irrigationNominalMs = config.irrigationMaxMs + 1u;
  TEST_ASSERT_FALSE(config.validate());

  config = validConfig();
  config.obstacleStopCm = config.distancePlausibleMaxCm;
  TEST_ASSERT_FALSE(config.validate());

  config = validConfig();
  config.linkTimeoutMs = 0;
  TEST_ASSERT_FALSE(config.validate());
}

void test_safe_startup_defaults_to_off(void) {
  Config config;
  MockSensors sensors;
  MockMotorDriver motors;
  MockPump pump;
  MockProbeServo probe;
  MockBuzzer buzzer;
  MockWatchdog watchdog;
  MockCommissioning commissioning;
  Rover rover(config, sensors, motors, pump, probe, buzzer, watchdog,
              commissioning);

  TEST_ASSERT_FALSE(rover.begin(0));
  TEST_ASSERT_EQUAL_INT(I(CommandResult::Rejected),
                        I(rover.submitCommand(move(1, Movement::Forward), 10)));
  rover.kick(10);
  rover.update(10);

  TEST_ASSERT_EQUAL_INT(I(FaultCode::ConfigInvalid), I(rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped), I(motors.movement));
  TEST_ASSERT_FALSE(pump.state);
  TEST_ASSERT_FALSE(rover.telemetry().commanded.probeDeploy);
  TEST_ASSERT_TRUE(rover.telemetry().confirmed.allSafe());
}

void test_emergency_stop_latches_until_released(void) {
  Fixture f;
  f.arm();
  TEST_ASSERT_EQUAL_INT(I(CommandResult::Accepted),
                        I(f.rover.submitCommand(move(2, Movement::Forward), 10)));
  tick(f, 10);
  TEST_ASSERT_EQUAL_INT(I(Movement::Forward), I(f.motors.movement));

  f.rover.requestEmergencyStop(10);
  f.rover.update(10);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::EmergencyStop), I(f.rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped), I(f.motors.movement));
  TEST_ASSERT_FALSE(f.pump.state);

  f.rover.recover(10);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::EmergencyStop), I(f.rover.telemetry().fault));

  f.rover.releaseEmergencyStop(20);
  tick(f, 30);
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped), I(f.motors.movement));
  TEST_ASSERT_EQUAL_INT(I(Arming::Disarmed), I(f.rover.telemetry().arming));
}

void test_invalid_readings_inhibit_irrigation(void) {
  Fixture f;
  f.arm();
  TEST_ASSERT_EQUAL_INT(I(CommandResult::Accepted),
                        I(f.rover.submitCommand(command(2, Mode::Autonomous), 10)));
  Command start = command(3, Mode::Autonomous);
  start.startMission = true;
  TEST_ASSERT_EQUAL_INT(I(CommandResult::Accepted),
                        I(f.rover.submitCommand(start, 10)));

  f.sensors.next.moisture.valid = false;
  tick(f, 10);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::InvalidSensorData),
                        I(f.rover.telemetry().fault));
  TEST_ASSERT_FALSE(f.pump.state);

  f.rover.recover(20);
  f.sensors.next = healthy(20);
  f.sensors.next.npk.valid = false;
  tick(f, 20);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::InvalidSensorData),
                        I(f.rover.telemetry().fault));
  TEST_ASSERT_FALSE(f.pump.state);
}

void test_probe_interlock_blocks_movement(void) {
  Fixture f;
  f.arm();
  f.probe.deployed = true;
  f.probe.known = true;

  TEST_ASSERT_EQUAL_INT(I(CommandResult::Blocked),
                        I(f.rover.submitCommand(move(2, Movement::Forward), 10)));
  tick(f, 10);
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped), I(f.motors.movement));

  // A deployed probe detected after motion started also forces a stop.
  f.probe.deployed = false;
  TEST_ASSERT_EQUAL_INT(I(CommandResult::Accepted),
                        I(f.rover.submitCommand(move(3, Movement::Forward), 20)));
  tick(f, 20);
  TEST_ASSERT_EQUAL_INT(I(Movement::Forward), I(f.motors.movement));

  f.probe.deployed = true;
  tick(f, 30);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::ProbeDeployed), I(f.rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped), I(f.motors.movement));
}

void test_low_battery_disables_actuators(void) {
  Fixture f;
  f.arm();
  f.sensors.next = healthy(10);
  f.sensors.next.battery.value = 5.0f;
  TEST_ASSERT_EQUAL_INT(I(CommandResult::Accepted),
                        I(f.rover.submitCommand(move(2, Movement::Forward), 10)));
  tick(f, 10);

  TEST_ASSERT_EQUAL_INT(I(FaultCode::LowBattery), I(f.rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped), I(f.motors.movement));
  TEST_ASSERT_FALSE(f.pump.state);
}

void test_pump_overrun_forces_shutdown(void) {
  Config config = validConfig();
  SafetySupervisor supervisor(config);
  SafetyInputs inputs = baseSafetyInputs(config);
  inputs.requested.pump = true;
  inputs.nowMs = 300;
  inputs.pumpRuntime.active = true;
  inputs.pumpRuntime.start = 0;

  TEST_ASSERT_EQUAL_INT(I(FaultCode::PumpOverrun), I(supervisor.evaluate(inputs)));

  inputs.pumpRuntime.start = 101;
  TEST_ASSERT_EQUAL_INT(I(FaultCode::None), I(supervisor.evaluate(inputs)));
}

void test_ultrasonic_timeout_stops_rover(void) {
  Fixture f;
  f.arm();
  f.sensors.next = healthy(10);
  f.sensors.next.distance.valid = false;
  TEST_ASSERT_EQUAL_INT(I(CommandResult::Accepted),
                        I(f.rover.submitCommand(move(2, Movement::Forward), 10)));
  tick(f, 10);

  TEST_ASSERT_EQUAL_INT(I(FaultCode::UltrasonicTimeout),
                        I(f.rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped), I(f.motors.movement));
}

void test_watchdog_timeout_is_detected(void) {
  Fixture f;
  f.rover.update(1500);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::WatchdogTimeout), I(f.rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped), I(f.motors.movement));
}

void test_wifi_loss_in_manual_stops_rover(void) {
  Fixture f;
  f.arm();
  TEST_ASSERT_EQUAL_INT(I(CommandResult::Accepted),
                        I(f.rover.submitCommand(move(2, Movement::Forward), 10)));
  f.rover.setLinkConnected(false, 10);
  f.rover.update(10);

  TEST_ASSERT_EQUAL_INT(I(FaultCode::WifiLostDuringManual),
                        I(f.rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(I(Movement::Stopped), I(f.motors.movement));
}

void test_probe_retract_failure_is_detected(void) {
  Fixture f;
  f.arm();

  f.probe.deployed = true;
  f.probe.known = false;
  f.probe.jammed = true;
  f.sensors.next = healthy(20);
  tick(f, 20);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::None), I(f.rover.telemetry().fault));

  f.sensors.next = healthy(1200);
  tick(f, 1200);
  TEST_ASSERT_EQUAL_INT(I(FaultCode::ProbeRetractFailure),
                        I(f.rover.telemetry().fault));
}

void test_mode_selection_is_safe_while_disarmed(void) {
  Fixture f;
  Command manual = command(2, Mode::Manual);
  TEST_ASSERT_EQUAL_INT(I(CommandResult::Accepted),
                        I(f.rover.submitCommand(manual, 10)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Mode::Manual),
                        static_cast<int>(f.rover.telemetry().mode));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Arming::Disarmed),
                        static_cast<int>(f.rover.telemetry().arming));
  TEST_ASSERT_TRUE(f.motors.isStopped());

  TEST_ASSERT_EQUAL_INT(I(CommandResult::Blocked),
                        I(f.rover.submitCommand(move(3, Movement::Forward), 10)));
  TEST_ASSERT_TRUE(f.motors.isStopped());
}
