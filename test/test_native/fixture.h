#pragma once

#include <unity.h>

#include "agrirover/config.h"
#include "agrirover/mock_hardware.h"
#include "agrirover/rover.h"
#include "agrirover/safety.h"

using namespace agrirover;

namespace testkit {

// Fixture values only. None of these are hardware specifications.
inline Config validConfig() {
  Config config;
  config.moistureTargetPct = 35.0f;
  config.moistureHysteresisPct = 5.0f;
  config.irrigationNominalMs = 100u;
  config.irrigationMaxMs = 200u;
  config.irrigationCooldownMs = 100u;
  config.irrigationBudgetMs = 200u;
  config.obstacleStopCm = 25.0f;
  config.distancePlausibleMaxCm = 400.0f;
  config.lowBatteryV = 6.6f;
  config.batteryMaxV = 12.0f;
  config.sensorTimeoutMs = 1000u;
  config.watchdogTimeoutMs = 1000u;
  config.linkTimeoutMs = 1000u;
  config.maxMotorPwm = 128u;
  config.missionMaxMs = 5000u;
  config.missionMaxSamples = 1u;
  config.navigationStepMs = 100u;
  config.settlingMs = 50u;
  config.sampleWaitMs = 50u;
  config.soakMs = 50u;
  return config;
}

inline SensorSnapshot healthy(uint32_t timestampMs = 0) {
  SensorSnapshot sensors;
  sensors.moisture.valid = true;
  sensors.moisture.value = 20.0f;
  sensors.moisture.timestampMs = timestampMs;
  sensors.temperature.valid = true;
  sensors.temperature.value = 27.4f;
  sensors.temperature.timestampMs = timestampMs;
  sensors.distance.valid = true;
  sensors.distance.value = 86.0f;
  sensors.distance.timestampMs = timestampMs;
  sensors.battery.valid = true;
  sensors.battery.value = 7.8f;
  sensors.battery.timestampMs = timestampMs;
  sensors.npk.valid = true;
  sensors.npk.nitrogen = 42;
  sensors.npk.phosphorus = 28;
  sensors.npk.potassium = 65;
  sensors.npk.timestampMs = timestampMs;
  return sensors;
}

inline Command command(uint32_t id, Mode mode = Mode::Manual) {
  Command cmd;
  cmd.id = id;
  cmd.timestampMs = 0;
  cmd.mode = mode;
  return cmd;
}

struct Fixture {
  Config config = validConfig();
  MockSensors sensors;
  MockMotorDriver motors;
  MockPump pump;
  MockProbeServo probe;
  MockBuzzer buzzer;
  MockWatchdog watchdog;
  MockCommissioning commissioning;
  Rover rover;

  Fixture() : Fixture(validConfig()) {}

  explicit Fixture(const Config& cfg)
      : config(cfg),
        rover(config, sensors, motors, pump, probe, buzzer, watchdog,
              commissioning) {
    sensors.next = healthy(0);
    TEST_ASSERT_TRUE(rover.begin(0));
    rover.setLinkConnected(true, 0);
    rover.setHeartbeat(0);
    rover.kick(0);
    rover.update(0);
  }

  void arm() {
    rover.arm(0);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(Arming::Armed),
                          static_cast<int>(rover.telemetry().arming));
  }
};

inline SafetyInputs baseSafetyInputs(const Config& config) {
  SafetyInputs inputs;
  inputs.nowMs = 10;
  inputs.commissioned = true;
  inputs.heartbeatCurrent = true;
  inputs.watchdog.active = true;
  inputs.watchdog.start = 0;
  inputs.sensors = healthy(0);
  return inputs;
}

}  // namespace testkit
