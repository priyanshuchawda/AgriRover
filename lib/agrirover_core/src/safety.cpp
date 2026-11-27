#include "agrirover/safety.h"

namespace agrirover {

bool SafetySupervisor::channelFresh(const SensorChannel& channel,
                                    uint32_t now) const {
  return channel.valid && fresh(now, channel.timestampMs,
                                config_.sensorTimeoutMs);
}

FaultCode SafetySupervisor::evaluate(const SafetyInputs& in) const {
  if (!config_.validate()) {
    return FaultCode::ConfigInvalid;
  }
  if (!in.commissioned) {
    return FaultCode::NotCommissioned;
  }
  if (in.arming == Arming::EmergencyStopped) {
    return FaultCode::EmergencyStop;
  }
  if (in.faultLatched && in.latchedFault != FaultCode::None) {
    return in.latchedFault;
  }

  uint32_t age = 0;
  if (elapsedSince(in.nowMs, in.watchdog, age) &&
      age > config_.watchdogTimeoutMs) {
    return FaultCode::WatchdogTimeout;
  }
  if (in.mode == Mode::Manual && !in.linkConnected) {
    return FaultCode::WifiLostDuringManual;
  }
  if ((in.mode == Mode::Manual || in.commandAge.active) &&
      !in.heartbeatCurrent) {
    return FaultCode::LinkTimeout;
  }
  if (elapsedSince(in.nowMs, in.commandAge, age) &&
      age > config_.linkTimeoutMs) {
    return FaultCode::LinkTimeout;
  }

  const SensorChannel& battery = in.sensors.battery;
  if (!channelFresh(battery, in.nowMs) ||
      !inRange(battery.value, 0.0f, config_.batteryMaxV) ||
      battery.value < config_.lowBatteryV) {
    return FaultCode::LowBattery;
  }

  const SensorChannel& distance = in.sensors.distance;
  if (!channelFresh(distance, in.nowMs) ||
      !inRange(distance.value, 0.0f, config_.distancePlausibleMaxCm)) {
    return FaultCode::UltrasonicTimeout;
  }
  if (distance.value < config_.obstacleStopCm &&
      in.requested.movement != Movement::Stopped) {
    return FaultCode::ObstacleDetected;
  }

  if (!channelFresh(in.sensors.moisture, in.nowMs) ||
      !inRange(in.sensors.moisture.value, 0.0f, 100.0f) ||
      !in.sensors.npk.valid ||
      !fresh(in.nowMs, in.sensors.npk.timestampMs, config_.sensorTimeoutMs)) {
    return FaultCode::InvalidSensorData;
  }
  if (in.sensors.temperature.valid &&
      (!fresh(in.nowMs, in.sensors.temperature.timestampMs,
              config_.sensorTimeoutMs) ||
       !inRange(in.sensors.temperature.value, -40.0f, 125.0f))) {
    return FaultCode::InvalidSensorData;
  }

  if (in.requested.probeDeploy &&
      in.requested.movement != Movement::Stopped) {
    return FaultCode::ActuatorConflict;
  }
  if (in.requested.pump &&
      (in.requested.movement != Movement::Stopped ||
       in.requested.probeDeploy || in.probeDeployed)) {
    return FaultCode::ActuatorConflict;
  }

  const bool actuatorRequested = in.requested.movement != Movement::Stopped ||
                                 in.requested.pump || in.requested.probeDeploy;
  if (elapsedSince(in.nowMs, in.retractRequest, age) &&
      age > config_.sensorTimeoutMs &&
      (!in.probePositionKnown || in.probeDeployed)) {
    return FaultCode::ProbeRetractFailure;
  }
  // An unknown position alone is a "retract in progress" condition. It only
  // becomes a fault if motion is requested or the retraction times out.
  if (!in.probePositionKnown && actuatorRequested) {
    return FaultCode::ProbePositionUnknown;
  }
  if (in.probeDeployed &&
      (in.requested.movement != Movement::Stopped || in.requested.pump)) {
    return FaultCode::ProbeDeployed;
  }

  if (elapsedSince(in.nowMs, in.pumpRuntime, age) &&
      age >= config_.irrigationMaxMs) {
    return FaultCode::PumpOverrun;
  }
  if (in.missionTimedOut) {
    return FaultCode::MissionTimeout;
  }
  return FaultCode::None;
}

}  // namespace agrirover
