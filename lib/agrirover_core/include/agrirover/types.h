#pragma once

#include <cstdint>

namespace agrirover {

enum class Mode : uint8_t {
  Manual = 0,
  Autonomous,
  Monitor,
  Fault
};

enum class Movement : uint8_t {
  Stopped = 0,
  Forward,
  Reverse,
  Left,
  Right
};

enum class FaultCode : uint8_t {
  None = 0,
  ConfigInvalid,
  EmergencyStop,
  WatchdogTimeout,
  WifiLostDuringManual,
  LowBattery,
  UltrasonicTimeout,
  InvalidSensorData,
  ObstacleDetected,
  ProbeDeployed,
  ProbeRetractFailure,
  PumpOverrun,
  ActuatorFailure,
  InvalidCommand
};

struct SensorSnapshot {
  uint32_t timestampMs = 0;
  bool moistureValid = false;
  float moisturePct = 0.0f;
  bool temperatureValid = false;
  float temperatureC = 0.0f;
  bool npkValid = false;
  uint16_t nitrogen = 0;
  uint16_t phosphorus = 0;
  uint16_t potassium = 0;
  bool distanceValid = false;
  float distanceCm = 0.0f;
  bool batteryValid = false;
  float batteryV = 0.0f;
};

struct ActuatorCommand {
  Movement movement = Movement::Stopped;
  uint8_t motorPwm = 0;
  bool pump = false;
  bool probeDeploy = false;
  bool buzzer = false;
};

struct Telemetry {
  Mode mode = Mode::Monitor;
  Movement movement = Movement::Stopped;
  FaultCode fault = FaultCode::None;
  SensorSnapshot sensors;
  ActuatorCommand actuators;
  uint32_t pumpRuntimeMs = 0;
  uint32_t lastIrrigationMs = 0;
  bool actuatorError = false;
  bool lastCommandRejected = false;
};

}  // namespace agrirover
