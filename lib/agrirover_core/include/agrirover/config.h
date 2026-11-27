#pragma once

#include <cstdint>

namespace agrirover {

// Every field defaults to zero: no electrical, chemical or mechanical value
// is invented. begin() refuses actuation until a calibrated config validates
// AND commissioning is explicitly approved.
struct Config {
  float moistureTargetPct = 0.0f;
  float moistureHysteresisPct = 0.0f;
  uint32_t irrigationNominalMs = 0;
  uint32_t irrigationMaxMs = 0;
  uint32_t irrigationCooldownMs = 0;
  uint32_t irrigationBudgetMs = 0;
  float obstacleStopCm = 0.0f;
  float distancePlausibleMaxCm = 0.0f;
  float lowBatteryV = 0.0f;
  float batteryMaxV = 0.0f;
  uint32_t sensorTimeoutMs = 0;
  uint32_t watchdogTimeoutMs = 0;
  uint32_t linkTimeoutMs = 0;
  uint8_t maxMotorPwm = 0;
  uint32_t missionMaxMs = 0;
  uint8_t missionMaxSamples = 0;
  uint32_t navigationStepMs = 0;
  uint32_t settlingMs = 0;
  uint32_t sampleWaitMs = 0;
  uint32_t soakMs = 0;

  bool validate() const;
};

bool isValid(const Config& config);

}  // namespace agrirover
