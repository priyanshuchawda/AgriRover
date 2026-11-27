#include "agrirover/safety.h"

namespace agrirover {

FaultCode SafetySupervisor::evaluate(const SafetyInputs& in) const {
  // Order defines fault priority. A single fault is reported per cycle;
  // applyOutputs() still forces every actuator into its safe state.
  if (!config_.validate()) {
    return FaultCode::ConfigInvalid;
  }
  if (in.estopLatched) {
    return FaultCode::EmergencyStop;
  }
  if (elapsedSince(in.nowMs, in.lastWatchdogKickMs) >
      config_.watchdogTimeoutMs) {
    return FaultCode::WatchdogTimeout;
  }
  if (in.mode == Mode::Manual && !in.linkConnected) {
    return FaultCode::WifiLostDuringManual;
  }
  if (!in.sensors.batteryValid || in.sensors.batteryV < config_.lowBatteryV) {
    return FaultCode::LowBattery;
  }
  if (!in.sensors.distanceValid) {
    if (in.desired != Movement::Stopped ||
        elapsedSince(in.nowMs, in.lastValidDistanceMs) >
            config_.sensorTimeoutMs) {
      return FaultCode::UltrasonicTimeout;
    }
  } else {
    if (in.sensors.distanceCm > config_.distancePlausibleMaxCm) {
      return FaultCode::InvalidSensorData;
    }
    if (in.sensors.distanceCm < config_.obstacleStopCm &&
        in.desired != Movement::Stopped) {
      return FaultCode::ObstacleDetected;
    }
  }
  if (!in.sensors.moistureValid || !in.sensors.npkValid) {
    return FaultCode::InvalidSensorData;
  }
  if (in.probeDeployed && in.desired != Movement::Stopped) {
    return FaultCode::ProbeDeployed;
  }
  if (in.probeRetractRequestedMs != kNoTimer && !in.probePositionKnown &&
      elapsedSince(in.nowMs, in.probeRetractRequestedMs) >
          config_.sensorTimeoutMs) {
    return FaultCode::ProbeRetractFailure;
  }
  if (in.pumpCommanded && in.pumpStartMs != kNoTimer &&
      elapsedSince(in.nowMs, in.pumpStartMs) >= config_.irrigationMaxMs) {
    return FaultCode::PumpOverrun;
  }
  return FaultCode::None;
}

}  // namespace agrirover
