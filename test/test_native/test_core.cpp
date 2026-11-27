#include <unity.h>

#include "agrirover/config.h"
#include "agrirover/mock_hardware.h"
#include "agrirover/rover.h"
#include "agrirover/safety.h"

using namespace agrirover;

namespace {

// Fixture values only. None of these are hardware specifications.
Config validConfig() {
  Config config;
  config.moistureTargetPct = 35.0f;
  config.moistureHysteresisPct = 5.0f;
  config.irrigationNominalMs = 2000u;
  config.irrigationMaxMs = 5000u;
  config.irrigationCooldownMs = 10000u;
  config.obstacleStopCm = 25.0f;
  config.distancePlausibleMaxCm = 400.0f;
  config.lowBatteryV = 6.6f;
  config.sensorTimeoutMs = 1000u;
  config.watchdogTimeoutMs = 1000u;
  config.linkTimeoutMs = 1000u;
  config.maxMotorPwm = 128u;
  return config;
}

SensorSnapshot healthy() {
  SensorSnapshot sensors;
  sensors.moistureValid = true;
  sensors.moisturePct = 20.0f;
  sensors.temperatureValid = true;
  sensors.temperatureC = 27.4f;
  sensors.npkValid = true;
  sensors.nitrogen = 42;
  sensors.phosphorus = 28;
  sensors.potassium = 65;
  sensors.distanceValid = true;
  sensors.distanceCm = 86.0f;
  sensors.batteryValid = true;
  sensors.batteryV = 7.8f;
  return sensors;
}

struct Fixture {
  Config config = validConfig();
  MockSensors sensors;
  MockMotorDriver motors;
  MockPump pump;
  MockProbeServo probe;
  MockBuzzer buzzer;
  MockWatchdog watchdog;
  Rover rover;

  Fixture()
      : rover(config, sensors, motors, pump, probe, buzzer, watchdog) {
    TEST_ASSERT_TRUE(rover.begin(0));
    sensors.next = healthy();
  }
};

int asInt(FaultCode fault) { return static_cast<int>(fault); }
int asInt(Movement movement) { return static_cast<int>(movement); }

}  // namespace

void setUp(void) {}
void tearDown(void) {}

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
}

void test_safe_startup_defaults_to_off(void) {
  Config config;
  MockSensors sensors;
  MockMotorDriver motors;
  MockPump pump;
  MockProbeServo probe;
  MockBuzzer buzzer;
  MockWatchdog watchdog;
  Rover rover(config, sensors, motors, pump, probe, buzzer, watchdog);

  TEST_ASSERT_FALSE(rover.begin(0));
  rover.setDesiredMovement(Movement::Forward);
  rover.update(10);

  TEST_ASSERT_EQUAL_INT(asInt(FaultCode::ConfigInvalid),
                        asInt(rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(asInt(Movement::Stopped), asInt(motors.movement));
  TEST_ASSERT_FALSE(pump.state);
  TEST_ASSERT_FALSE(rover.telemetry().actuators.probeDeploy);
}

void test_emergency_stop_latches_until_released(void) {
  Fixture f;
  f.rover.setMode(Mode::Manual);
  f.rover.setLinkConnected(true);
  f.rover.setDesiredMovement(Movement::Forward);
  f.rover.setMotorPwm(200);
  f.rover.kick(0);
  f.rover.update(10);
  TEST_ASSERT_EQUAL_INT(asInt(Movement::Forward), asInt(f.motors.movement));

  f.rover.requestEmergencyStop();
  f.rover.update(20);
  TEST_ASSERT_EQUAL_INT(asInt(FaultCode::EmergencyStop),
                        asInt(f.rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(asInt(Movement::Stopped), asInt(f.motors.movement));
  TEST_ASSERT_FALSE(f.pump.state);

  f.rover.clearFault();
  TEST_ASSERT_EQUAL_INT(asInt(FaultCode::EmergencyStop),
                        asInt(f.rover.telemetry().fault));

  f.rover.releaseEmergencyStop();
  f.rover.kick(20);
  f.rover.update(30);
  TEST_ASSERT_EQUAL_INT(asInt(Movement::Forward), asInt(f.motors.movement));
}

void test_invalid_readings_inhibit_irrigation(void) {
  Fixture f;
  f.rover.setMode(Mode::Autonomous);

  f.sensors.next.moistureValid = false;
  f.rover.kick(0);
  f.rover.update(10);
  TEST_ASSERT_EQUAL_INT(asInt(FaultCode::InvalidSensorData),
                        asInt(f.rover.telemetry().fault));
  TEST_ASSERT_FALSE(f.pump.state);

  f.sensors.next = healthy();
  f.sensors.next.npkValid = false;
  f.rover.clearFault();
  f.rover.kick(20);
  f.rover.update(30);
  TEST_ASSERT_EQUAL_INT(asInt(FaultCode::InvalidSensorData),
                        asInt(f.rover.telemetry().fault));
  TEST_ASSERT_FALSE(f.pump.state);
}

void test_probe_interlock_blocks_movement(void) {
  Fixture f;
  f.probe.deployed = true;
  f.probe.known = true;
  f.rover.setMode(Mode::Manual);
  f.rover.setLinkConnected(true);
  f.rover.setDesiredMovement(Movement::Forward);
  f.rover.kick(0);
  f.rover.update(10);

  TEST_ASSERT_EQUAL_INT(asInt(FaultCode::ProbeDeployed),
                        asInt(f.rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(asInt(Movement::Stopped), asInt(f.motors.movement));
}

void test_low_battery_disables_actuators(void) {
  Fixture f;
  f.rover.setMode(Mode::Manual);
  f.rover.setLinkConnected(true);
  f.rover.setDesiredMovement(Movement::Forward);
  f.sensors.next.batteryV = 5.0f;
  f.rover.kick(0);
  f.rover.update(10);

  TEST_ASSERT_EQUAL_INT(asInt(FaultCode::LowBattery),
                        asInt(f.rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(asInt(Movement::Stopped), asInt(f.motors.movement));
  TEST_ASSERT_FALSE(f.pump.state);
}

void test_pump_overrun_forces_shutdown(void) {
  Fixture f;
  f.rover.setMode(Mode::Autonomous);
  f.sensors.next.moisturePct = 20.0f;
  f.rover.kick(0);
  f.rover.update(1);
  TEST_ASSERT_TRUE(f.pump.state);

  f.rover.kick(1000);
  f.rover.update(1000);
  TEST_ASSERT_TRUE(f.pump.state);

  f.rover.kick(6000);
  f.rover.update(6000);
  TEST_ASSERT_EQUAL_INT(asInt(FaultCode::PumpOverrun),
                        asInt(f.rover.telemetry().fault));
  TEST_ASSERT_FALSE(f.pump.state);
}

void test_ultrasonic_timeout_stops_rover(void) {
  Fixture f;
  f.rover.setMode(Mode::Manual);
  f.rover.setLinkConnected(true);
  f.rover.setDesiredMovement(Movement::Forward);
  f.sensors.next.distanceValid = false;
  f.rover.kick(1500);
  f.rover.update(1500);

  TEST_ASSERT_EQUAL_INT(asInt(FaultCode::UltrasonicTimeout),
                        asInt(f.rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(asInt(Movement::Stopped), asInt(f.motors.movement));
}

void test_watchdog_timeout_is_detected(void) {
  Fixture f;
  f.rover.update(1500);  // deliberately no kick after begin(0)

  TEST_ASSERT_EQUAL_INT(asInt(FaultCode::WatchdogTimeout),
                        asInt(f.rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(asInt(Movement::Stopped), asInt(f.motors.movement));
}

void test_wifi_loss_in_manual_stops_rover(void) {
  Fixture f;
  f.rover.setMode(Mode::Manual);
  f.rover.setLinkConnected(false);
  f.rover.setDesiredMovement(Movement::Forward);
  f.rover.kick(0);
  f.rover.update(10);

  TEST_ASSERT_EQUAL_INT(asInt(FaultCode::WifiLostDuringManual),
                        asInt(f.rover.telemetry().fault));
  TEST_ASSERT_EQUAL_INT(asInt(Movement::Stopped), asInt(f.motors.movement));
}

void test_probe_retract_failure_is_detected(void) {
  Fixture f;
  f.probe.deployed = true;
  f.probe.known = false;
  f.rover.setProbeDeployed(false);
  f.rover.kick(0);
  f.rover.update(0);
  TEST_ASSERT_EQUAL_INT(asInt(FaultCode::None),
                        asInt(f.rover.telemetry().fault));

  f.rover.kick(1500);
  f.rover.update(1500);
  TEST_ASSERT_EQUAL_INT(asInt(FaultCode::ProbeRetractFailure),
                        asInt(f.rover.telemetry().fault));
}

void test_irrigation_hysteresis_and_cooldown(void) {
  Fixture f;
  f.rover.setMode(Mode::Autonomous);
  f.sensors.next.moisturePct = 20.0f;
  f.rover.kick(0);
  f.rover.update(1);
  TEST_ASSERT_TRUE(f.pump.state);

  f.sensors.next.moisturePct = 40.0f;
  f.rover.kick(100);
  f.rover.update(100);
  TEST_ASSERT_FALSE(f.pump.state);

  f.sensors.next.moisturePct = 20.0f;
  f.rover.kick(200);
  f.rover.update(200);
  TEST_ASSERT_FALSE(f.pump.state);  // cooldown

  f.rover.kick(10300);
  f.rover.update(10300);
  TEST_ASSERT_TRUE(f.pump.state);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_config_validation_rejects_uncalibrated_values);
  RUN_TEST(test_safe_startup_defaults_to_off);
  RUN_TEST(test_emergency_stop_latches_until_released);
  RUN_TEST(test_invalid_readings_inhibit_irrigation);
  RUN_TEST(test_probe_interlock_blocks_movement);
  RUN_TEST(test_low_battery_disables_actuators);
  RUN_TEST(test_pump_overrun_forces_shutdown);
  RUN_TEST(test_ultrasonic_timeout_stops_rover);
  RUN_TEST(test_watchdog_timeout_is_detected);
  RUN_TEST(test_wifi_loss_in_manual_stops_rover);
  RUN_TEST(test_probe_retract_failure_is_detected);
  RUN_TEST(test_irrigation_hysteresis_and_cooldown);
  return UNITY_END();
}
