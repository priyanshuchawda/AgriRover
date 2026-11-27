#include <cstdio>

#include "agrirover/config.h"
#include "agrirover/mock_hardware.h"
#include "agrirover/rover.h"

using namespace agrirover;

namespace {

Config calibratedConfig() {
  // Test/simulation values only. These are NOT hardware specifications.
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

SensorSnapshot healthySensors() {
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

const char* modeName(Mode mode) {
  switch (mode) {
    case Mode::Manual: return "manual";
    case Mode::Autonomous: return "autonomous";
    case Mode::Monitor: return "monitor";
    case Mode::Fault: return "FAULT";
    default: return "unknown";
  }
}

const char* movementName(Movement movement) {
  switch (movement) {
    case Movement::Stopped: return "stopped";
    case Movement::Forward: return "forward";
    case Movement::Reverse: return "reverse";
    case Movement::Left: return "left";
    case Movement::Right: return "right";
    default: return "unknown";
  }
}

const char* faultName(FaultCode fault) {
  switch (fault) {
    case FaultCode::None: return "none";
    case FaultCode::ConfigInvalid: return "config_invalid";
    case FaultCode::EmergencyStop: return "emergency_stop";
    case FaultCode::WatchdogTimeout: return "watchdog_timeout";
    case FaultCode::WifiLostDuringManual: return "wifi_lost_manual";
    case FaultCode::LowBattery: return "low_battery";
    case FaultCode::UltrasonicTimeout: return "ultrasonic_timeout";
    case FaultCode::InvalidSensorData: return "invalid_sensor_data";
    case FaultCode::ObstacleDetected: return "obstacle_detected";
    case FaultCode::ProbeDeployed: return "probe_deployed";
    case FaultCode::ProbeRetractFailure: return "probe_retract_failure";
    case FaultCode::PumpOverrun: return "pump_overrun";
    case FaultCode::ActuatorFailure: return "actuator_failure";
    case FaultCode::InvalidCommand: return "invalid_command";
    default: return "unknown";
  }
}

void printState(const char* label, const Rover& rover) {
  const Telemetry& t = rover.telemetry();
  std::printf("%-18s mode=%-10s move=%-8s pump=%-3s fault=%s\n", label,
              modeName(t.mode), movementName(t.movement),
              t.actuators.pump ? "ON" : "OFF", faultName(t.fault));
}

}  // namespace

int main() {
  Config config = calibratedConfig();
  MockSensors sensors;
  MockMotorDriver motors;
  MockPump pump;
  MockProbeServo probe;
  MockBuzzer buzzer;
  MockWatchdog watchdog;
  Rover rover(config, sensors, motors, pump, probe, buzzer, watchdog);

  if (!rover.begin(0)) {
    std::puts("configuration rejected");
    return 1;
  }
  sensors.next = healthySensors();

  rover.setLinkConnected(true);
  rover.setMode(Mode::Manual);
  rover.setDesiredMovement(Movement::Forward);
  rover.setMotorPwm(80);
  rover.kick(0);
  rover.update(10);
  printState("manual drive", rover);

  rover.setMode(Mode::Autonomous);
  rover.setDesiredMovement(Movement::Stopped);
  rover.kick(20);
  rover.update(30);
  printState("auto irrigation", rover);

  sensors.next.distanceValid = false;
  rover.setDesiredMovement(Movement::Forward);
  rover.kick(1500);
  rover.update(1500);
  printState("sensor timeout", rover);

  rover.requestEmergencyStop();
  rover.update(1510);
  printState("emergency stop", rover);

  return 0;
}
