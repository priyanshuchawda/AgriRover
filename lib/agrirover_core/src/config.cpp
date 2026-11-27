#include "agrirover/config.h"

#include "agrirover/time.h"

namespace agrirover {

bool Config::validate() const {
  if (!inRange(moistureTargetPct, 1.0f, 100.0f)) {
    return false;
  }
  if (!inRange(moistureHysteresisPct, 0.0f, 99.0f) ||
      moistureHysteresisPct >= moistureTargetPct) {
    return false;
  }
  if (irrigationNominalMs == 0 || irrigationMaxMs == 0 ||
      irrigationCooldownMs == 0 || irrigationBudgetMs == 0) {
    return false;
  }
  if (irrigationNominalMs > irrigationMaxMs) {
    return false;
  }
  if (!inRange(obstacleStopCm, 1.0f, 10000.0f) ||
      !inRange(distancePlausibleMaxCm, 1.0f, 100000.0f) ||
      obstacleStopCm >= distancePlausibleMaxCm) {
    return false;
  }
  if (!inRange(lowBatteryV, 0.1f, 1000.0f) ||
      !inRange(batteryMaxV, lowBatteryV + 0.1f, 1000.0f)) {
    return false;
  }
  if (sensorTimeoutMs == 0 || watchdogTimeoutMs == 0 || linkTimeoutMs == 0) {
    return false;
  }
  if (maxMotorPwm == 0 || maxMotorPwm > 255) {
    return false;
  }
  if (missionMaxMs == 0 || missionMaxSamples == 0 || navigationStepMs == 0 ||
      settlingMs == 0 || sampleWaitMs == 0 || soakMs == 0) {
    return false;
  }
  return true;
}

bool isValid(const Config& config) {
  return config.validate();
}

}  // namespace agrirover
