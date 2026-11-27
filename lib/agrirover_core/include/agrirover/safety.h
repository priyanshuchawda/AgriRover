#pragma once

#include "agrirover/config.h"
#include "agrirover/time.h"
#include "agrirover/types.h"

namespace agrirover {

struct SafetyInputs {
  uint32_t nowMs = 0;
  Mode mode = Mode::Monitor;
  Arming arming = Arming::Disarmed;
  bool commissioned = false;
  bool faultLatched = false;
  FaultCode latchedFault = FaultCode::None;
  bool linkConnected = false;
  bool heartbeatCurrent = true;
  Timer commandAge;
  Timer watchdog;
  SensorSnapshot sensors;
  ActuatorCommand requested;
  bool probePositionKnown = true;
  bool probeDeployed = false;
  Timer retractRequest;
  Timer pumpRuntime;
  bool missionTimedOut = false;
};

// Pure policy evaluation: no side effects, no hardware access, no system time.
class SafetySupervisor {
 public:
  explicit SafetySupervisor(const Config& config) : config_(config) {}

  FaultCode evaluate(const SafetyInputs& inputs) const;

 private:
  bool channelFresh(const SensorChannel& channel, uint32_t now) const;
  const Config& config_;
};

}  // namespace agrirover
