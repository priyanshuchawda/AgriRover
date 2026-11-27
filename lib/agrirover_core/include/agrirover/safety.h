#pragma once

#include "agrirover/config.h"
#include "agrirover/time.h"
#include "agrirover/types.h"

namespace agrirover {

struct SafetyInputs {
  uint32_t nowMs = 0;
  Mode mode = Mode::Monitor;
  Movement desired = Movement::Stopped;
  bool linkConnected = false;
  SensorSnapshot sensors;
  bool probeDeployed = false;
  bool probePositionKnown = true;
  bool pumpCommanded = false;
  uint32_t pumpStartMs = kNoTimer;
  uint32_t lastValidDistanceMs = 0;
  uint32_t lastWatchdogKickMs = 0;
  uint32_t probeRetractRequestedMs = kNoTimer;
  bool estopLatched = false;
};

// Pure policy evaluation: no side effects, no hardware access, no time sourced
// from the system clock. Returns the single highest-priority active fault.
class SafetySupervisor {
 public:
  explicit SafetySupervisor(const Config& config) : config_(config) {}

  FaultCode evaluate(const SafetyInputs& inputs) const;

 private:
  const Config& config_;
};

}  // namespace agrirover
