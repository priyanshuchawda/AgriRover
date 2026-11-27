#pragma once

#include <cstdint>

namespace agrirover {

// Every field defaults to 0/unknown on purpose. No electrical, chemical or
// mechanical value is invented. begin() refuses to enable actuators until a
// calibrated configuration is loaded and validate() succeeds.
struct Config {
  float moistureTargetPct = 0.0f;
  float moistureHysteresisPct = 0.0f;
  uint32_t irrigationNominalMs = 0;
  uint32_t irrigationMaxMs = 0;
  uint32_t irrigationCooldownMs = 0;
  float obstacleStopCm = 0.0f;
  float distancePlausibleMaxCm = 0.0f;
  float lowBatteryV = 0.0f;
  uint32_t sensorTimeoutMs = 0;
  uint32_t watchdogTimeoutMs = 0;
  uint32_t linkTimeoutMs = 0;
  uint8_t maxMotorPwm = 0;

  bool validate() const;
};

bool isValid(const Config& config);

}  // namespace agrirover
