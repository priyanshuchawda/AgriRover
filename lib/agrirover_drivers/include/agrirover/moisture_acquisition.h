#pragma once

#include <cstdint>

namespace agrirover {
namespace drivers {

struct MoistureCalibrationPoint {
  uint32_t raw = 0u;
  float percent = 0.0f;
};

struct MoistureCalibration {
  uint32_t adcMax = 0u;
  MoistureCalibrationPoint pointA;
  MoistureCalibrationPoint pointB;

  bool valid() const noexcept;
};

struct MoistureReading {
  bool valid = false;
  float percent = 0.0f;
  uint32_t rawAdc = 0u;
  uint32_t timestampMs = 0u;
};

class MoistureAcquisition {
 public:
  explicit MoistureAcquisition(
      const MoistureCalibration& calibration) noexcept
      : calibration_(calibration) {}

  bool configured() const noexcept;
  MoistureReading sample(uint32_t rawAdc, uint32_t timestampMs) const noexcept;

 private:
  MoistureCalibration calibration_;
};

}  // namespace drivers
}  // namespace agrirover
