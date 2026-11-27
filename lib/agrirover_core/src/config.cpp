#include "agrirover/config.h"

namespace agrirover {
namespace {

bool positive(float value) {
  // value != value detects NaN without pulling <cmath> into the firmware.
  return value > 0.0f && value == value;
}

bool nonNegative(float value) {
  return value >= 0.0f && value == value;
}

}  // namespace

bool Config::validate() const {
  if (!positive(moistureTargetPct) || moistureTargetPct > 100.0f) {
    return false;
  }
  if (!nonNegative(moistureHysteresisPct) ||
      moistureHysteresisPct >= moistureTargetPct) {
    return false;
  }
  if (irrigationNominalMs == 0 || irrigationMaxMs == 0 ||
      irrigationCooldownMs == 0) {
    return false;
  }
  if (irrigationNominalMs > irrigationMaxMs) {
    return false;
  }
  if (!positive(obstacleStopCm) || !positive(distancePlausibleMaxCm) ||
      obstacleStopCm >= distancePlausibleMaxCm) {
    return false;
  }
  if (!positive(lowBatteryV)) {
    return false;
  }
  if (sensorTimeoutMs == 0 || watchdogTimeoutMs == 0 || linkTimeoutMs == 0) {
    return false;
  }
  if (maxMotorPwm == 0 || maxMotorPwm > 255) {
    return false;
  }
  return true;
}

bool isValid(const Config& config) {
  return config.validate();
}

}  // namespace agrirover
