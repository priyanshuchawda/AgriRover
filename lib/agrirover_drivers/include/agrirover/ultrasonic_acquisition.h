#pragma once

#include <cstdint>

namespace agrirover {
namespace drivers {

enum class UltrasonicState : uint8_t {
  Unconfigured = 0,
  Idle,
  AwaitingPulse,
  Ready,
  TimedOut,
  InvalidData
};

struct UltrasonicConfig {
  // Every value is caller-supplied. cmPerUs is the one-way conversion scale:
  // distanceCm = pulseDurationUs * cmPerUs / 2.
  uint32_t timeoutUs = 0u;
  float cmPerUs = 0.0f;
  float minDistanceCm = 0.0f;
  float maxDistanceCm = 0.0f;

  bool valid() const noexcept;
};

struct UltrasonicReading {
  bool valid = false;
  float distanceCm = 0.0f;
  uint32_t pulseDurationUs = 0u;
  uint32_t timestampMs = 0u;
};

// Non-blocking state machine. Callers supply all times and the measured pulse
// duration; there are no interrupts, callbacks, sleeps or GPIO operations.
class UltrasonicAcquisition {
 public:
  explicit UltrasonicAcquisition(const UltrasonicConfig& config) noexcept;

  bool configured() const noexcept;
  UltrasonicState state() const noexcept { return state_; }
  UltrasonicReading reading() const noexcept { return reading_; }
  uint32_t lastUpdateMs() const noexcept { return lastUpdateMs_; }

  bool start(uint32_t nowUs, uint32_t nowMs) noexcept;

  // Callback-free input: the caller passes a pulse already measured elsewhere.
  bool submitPulseDuration(uint32_t pulseDurationUs, uint32_t timestampMs,
                           uint32_t nowUs, uint32_t nowMs) noexcept;

  // Polls the timeout without waiting; safe to call with explicit times.
  UltrasonicReading update(uint32_t nowUs, uint32_t nowMs) noexcept;

  void reset() noexcept;

 private:
  UltrasonicConfig config_;
  UltrasonicState state_ = UltrasonicState::Unconfigured;
  UltrasonicReading reading_{};
  uint32_t startedUs_ = 0u;
  uint32_t lastUpdateMs_ = 0u;
};

}  // namespace drivers
}  // namespace agrirover
