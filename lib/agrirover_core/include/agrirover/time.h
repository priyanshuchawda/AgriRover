#pragma once

#include <cstdint>

namespace agrirover {

// Sentinel for "timer has never been started". 0xFFFFFFFF is far outside any
// realistic single-session millis() range and avoids 0-vs-"unset" ambiguity.
constexpr uint32_t kNoTimer = 0xFFFFFFFFu;

inline uint32_t elapsedSince(uint32_t now, uint32_t start) {
  if (start == kNoTimer) {
    return kNoTimer;
  }
  return now >= start ? (now - start) : 0u;
}

inline uint8_t clampPwm(uint16_t value, uint8_t limit) {
  return value > limit ? limit : static_cast<uint8_t>(value);
}

}  // namespace agrirover
