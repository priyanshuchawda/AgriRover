#pragma once

#include "agrirover/config.h"
#include "agrirover/time.h"
#include "agrirover/types.h"

namespace agrirover {

struct AutonomousOutput {
  Movement movement = Movement::Stopped;
  uint8_t pwm = 0;
  bool pump = false;
  bool probeDeploy = false;
};

// Deterministic, deadline-driven mission controller. It never blocks and
// never claims accurate position: movement is time-based and yields only
// estimated sampling locations until wheel encoders are commissioned.
class AutonomousController {
 public:
  explicit AutonomousController(const Config& config) : config_(config) {}

  void reset(uint32_t now);
  void start(uint32_t now);
  void stop(uint32_t now);
  void onFault(uint32_t now);
  void onEstop(uint32_t now);

  void update(uint32_t now, Arming arming, const SensorSnapshot& sensors,
              AutonomousOutput& out);

  AutoState state() const { return state_; }
  uint32_t samples() const { return samples_; }
  bool missionTimedOut() const { return missionTimedOut_; }

 private:
  void transition(AutoState next, uint32_t now);
  uint32_t irrigationDuration(const SensorSnapshot& sensors) const;

  const Config& config_;
  AutoState state_ = AutoState::Disarmed;
  Timer stateTimer_;
  Timer missionTimer_;
  Timer irrigationTimer_;
  uint32_t samples_ = 0;
  uint32_t irrigationUsedMs_ = 0;
  uint32_t irrigationPlannedMs_ = 0;
  Timer cooldownTimer_;
  bool cooldownActive_ = false;
  bool missionRunning_ = false;
  bool missionTimedOut_ = false;
  bool irrigationPending_ = false;
};

}  // namespace agrirover
