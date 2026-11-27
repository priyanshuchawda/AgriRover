#pragma once

#include <cstdint>

#include "agrirover/types.h"

namespace agrirover {
namespace drivers {

// Opaque sentinel; never represents a board pin. Defaults are deliberately
// invalid so an unconfigured driver cannot produce an actuation state.
inline constexpr uint8_t kUndefinedPin = 0xFFu;

struct L298NPinConfig {
  uint8_t leftEnable = kUndefinedPin;
  uint8_t leftIn1 = kUndefinedPin;
  uint8_t leftIn2 = kUndefinedPin;
  uint8_t rightEnable = kUndefinedPin;
  uint8_t rightIn1 = kUndefinedPin;
  uint8_t rightIn2 = kUndefinedPin;

  bool valid() const noexcept;
};

struct HBridgeDriveState {
  bool enable = false;
  bool in1 = false;
  bool in2 = false;
  uint8_t pwm = 0;
};

struct MotorDriveState {
  HBridgeDriveState left;
  HBridgeDriveState right;

  bool allOff() const noexcept;
};

class L298NLogic {
 public:
  explicit constexpr L298NLogic(const L298NPinConfig& config) noexcept
      : config_(config) {}

  bool configured() const noexcept;
  const L298NPinConfig& config() const noexcept { return config_; }

  // Logic-only translation. Direction convention: IN1=true/IN2=false is
  // forward; turning drives one side forward and the other in reverse.
  MotorDriveState map(Movement movement, uint8_t pwm) const noexcept;

  static MotorDriveState allOff() noexcept;

 private:
  L298NPinConfig config_;
};

inline bool operator==(const HBridgeDriveState& lhs,
                       const HBridgeDriveState& rhs) noexcept {
  return lhs.enable == rhs.enable && lhs.in1 == rhs.in1 &&
         lhs.in2 == rhs.in2 && lhs.pwm == rhs.pwm;
}

inline bool operator!=(const HBridgeDriveState& lhs,
                       const HBridgeDriveState& rhs) noexcept {
  return !(lhs == rhs);
}

inline bool operator==(const MotorDriveState& lhs,
                       const MotorDriveState& rhs) noexcept {
  return lhs.left == rhs.left && lhs.right == rhs.right;
}

inline bool operator!=(const MotorDriveState& lhs,
                       const MotorDriveState& rhs) noexcept {
  return !(lhs == rhs);
}

}  // namespace drivers
}  // namespace agrirover
