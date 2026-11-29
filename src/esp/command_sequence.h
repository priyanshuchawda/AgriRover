#pragma once

#include <cstdint>

// All ESP8266 command transports share one strictly increasing Rover ID
// sequence so local dashboard and Blynk commands cannot invalidate each other.
inline uint32_t nextEspCommandId(uint32_t& sequence) {
  sequence = sequence == 0xFFFFFFFFu ? 1u : sequence + 1u;
  return sequence;
}
