#pragma once

#include <cstdint>

#include "agrirover/time.h"

namespace agrirover {

enum class Mode : uint8_t { Manual = 0, Autonomous, Monitor, Fault };

enum class Arming : uint8_t {
  Disarmed = 0,
  Armed,
  FaultLatched,
  EmergencyStopped
};

enum class Movement : uint8_t {
  Stopped = 0,
  Forward,
  Reverse,
  Left,
  Right
};

enum class AutoState : uint8_t {
  Disarmed = 0,
  Idle,
  Preflight,
  Navigating,
  ObstacleStopped,
  Settling,
  DeployingProbe,
  WaitingForSample,
  EvaluatingSoil,
  Irrigating,
  SoakDelay,
  RetractingProbe,
  SampleComplete,
  MissionComplete,
  Fault,
  EmergencyStopped
};

enum class FaultCode : uint8_t {
  None = 0,
  ConfigInvalid,
  NotCommissioned,
  EmergencyStop,
  ActuatorFailure,
  WatchdogTimeout,
  LinkTimeout,
  WifiLostDuringManual,
  LowBattery,
  UltrasonicTimeout,
  InvalidSensorData,
  ObstacleDetected,
  ProbeDeployed,
  ProbePositionUnknown,
  ProbeRetractFailure,
  ActuatorConflict,
  PumpOverrun,
  MissionTimeout,
  InvalidCommand
};

struct SensorChannel {
  bool valid = false;
  float value = 0.0f;
  uint32_t timestampMs = 0;  // acquisition time supplied by the driver
};

struct NpkReading {
  bool valid = false;
  uint16_t nitrogen = 0;
  uint16_t phosphorus = 0;
  uint16_t potassium = 0;
  uint32_t timestampMs = 0;
};

struct SensorSnapshot {
  SensorChannel moisture;
  SensorChannel temperature;
  SensorChannel distance;
  SensorChannel battery;
  NpkReading npk;
};

struct ActuatorCommand {
  Movement movement = Movement::Stopped;
  uint8_t motorPwm = 0;
  bool pump = false;
  bool probeDeploy = false;
  bool buzzer = false;
};

struct ActuatorConfirmation {
  bool motorsStopped = true;
  bool pumpOff = true;
  bool probeRetracted = true;

  bool allSafe() const { return motorsStopped && pumpOff && probeRetracted; }
};

struct Command {
  uint32_t id = 0;
  uint32_t timestampMs = 0;
  Mode mode = Mode::Monitor;
  Movement movement = Movement::Stopped;
  uint8_t pwm = 0;
  bool probeDeploy = false;
  bool arm = false;
  bool disarm = false;
  bool emergencyStop = false;
  bool releaseEstop = false;
  bool recover = false;
  bool startMission = false;
};

enum class CommandResult : uint8_t {
  Accepted = 0,
  Rejected,
  Blocked
};

struct Telemetry {
  Movement movement = Movement::Stopped;
  Mode mode = Mode::Monitor;
  Arming arming = Arming::Disarmed;
  AutoState autoState = AutoState::Disarmed;
  FaultCode fault = FaultCode::None;
  bool faultLatched = false;
  SensorSnapshot sensors;
  ActuatorCommand requested;
  ActuatorCommand commanded;
  ActuatorConfirmation confirmed;
  uint32_t pumpRuntimeMs = 0;
  uint32_t lastIrrigationMs = 0;
  uint32_t samplesCollected = 0;
  uint32_t missionElapsedMs = 0;
  bool actuatorError = false;
  bool lastCommandRejected = false;
  bool linkConnected = false;
  bool heartbeatCurrent = false;
};

}  // namespace agrirover
