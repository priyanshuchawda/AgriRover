#pragma once

#include <cstdint>

namespace agrirover {

// A timer is valid only when `active` is true. This avoids a sentinel value
// colliding with a real millis() reading of 0 or 0xFFFFFFFF after rollover.
struct Timer {
  bool active = false;
  uint32_t start = 0;

  void arm(uint32_t now) {
    active = true;
    start = now;
  }

  void clear() {
    active = false;
    start = 0;
  }
};

// Unsigned modular subtraction is rollover-safe for elapsed spans below 2^32
// ms (~49 days). No wrap correction is needed or valid beyond that span.
inline bool elapsedSince(uint32_t now, const Timer& timer, uint32_t& out) {
  if (!timer.active) {
    out = 0;
    return false;
  }
  out = now - timer.start;
  return true;
}

// Wrap-safe freshness check for a sensor acquisition timestamp.
inline bool fresh(uint32_t now, uint32_t timestamp, uint32_t timeoutMs) {
  return (now - timestamp) <= timeoutMs;
}

// NaN and infinities fail these comparisons without requiring <cmath>.
inline bool inRange(float value, float low, float high) {
  return value >= low && value <= high;
}

inline uint8_t clampPwm(uint16_t value, uint8_t limit) {
  return value > limit ? limit : static_cast<uint8_t>(value);
}

}  // namespace agrirover
