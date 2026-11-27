#pragma once

#include <cstdint>

namespace agrirover {
namespace drivers {

struct BatteryConfig {
  // Caller-supplied conversion parameters; no chemistry or cell count is
  // assumed. dividerRatio multiplies the measured ADC voltage.
  float referenceVoltageV = 0.0f;
  float adcMax = 0.0f;
  float dividerRatio = 0.0f;
  float minVoltageV = 0.0f;
  float maxVoltageV = 0.0f;
  float lowVoltageThresholdV = 0.0f;

  bool valid() const noexcept;
};

struct BatteryReading {
  bool valid = false;
  float voltageV = 0.0f;
  bool low = false;
  uint32_t rawAdc = 0u;
  uint32_t timestampMs = 0u;
};

class BatteryMonitor {
 public:
  explicit BatteryMonitor(const BatteryConfig& config) noexcept
      : config_(config) {}

  bool configured() const noexcept;
  BatteryReading sample(uint32_t rawAdc, uint32_t timestampMs) const noexcept;

 private:
  BatteryConfig config_;
};

}  // namespace drivers
}  // namespace agrirover
