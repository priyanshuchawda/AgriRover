#pragma once

#include "agrirover/config.h"
#include "agrirover/interfaces.h"
#include "agrirover/safety.h"
#include "agrirover/types.h"

namespace agrirover {

// Non-blocking finite state machine. All time arrives via update(nowMs)/kick(nowMs)
// so native tests and the simulator are deterministic.
class Rover {
 public:
  Rover(const Config& config, ISensors& sensors, IMotorDriver& motors,
        IPump& pump, IProbeServo& probe, IBuzzer& buzzer, IWatchdog& watchdog);

  bool begin(uint32_t nowMs);
  void update(uint32_t nowMs);

  void setMode(Mode mode);
  void setDesiredMovement(Movement movement);
  void setMotorPwm(uint8_t pwm);
  void setProbeDeployed(bool deployed);
  void setLinkConnected(bool connected);

  void requestEmergencyStop();
  void releaseEmergencyStop();
  void clearFault();
  void kick(uint32_t nowMs);

  const Telemetry& telemetry() const { return telemetry_; }
  const Config& config() const { return config_; }

 private:
  void computeIrrigation(uint32_t nowMs, const SensorSnapshot& sensors,
                         bool& pumpWanted) const;
  void applyOutputs(FaultCode fault, Movement desired, bool pumpWanted,
                    bool probeWanted, uint32_t nowMs);

  Config config_;
  ISensors& sensors_;
  IMotorDriver& motors_;
  IPump& pump_;
  IProbeServo& probe_;
  IBuzzer& buzzer_;
  IWatchdog& watchdog_;
  SafetySupervisor safety_;

  Telemetry telemetry_;
  Mode requestedMode_ = Mode::Monitor;
  Movement desiredMovement_ = Movement::Stopped;
  uint8_t requestedPwm_ = 0;
  bool probeDeployRequested_ = false;
  bool linkConnected_ = false;
  bool estopLatched_ = false;
  bool retractPending_ = false;

  uint32_t lastUpdateMs_ = 0;
  uint32_t lastWatchdogKickMs_ = 0;
  uint32_t lastValidDistanceMs_ = 0;
  uint32_t pumpStartMs_ = kNoTimer;
  uint32_t lastIrrigationEndMs_ = kNoTimer;
  uint32_t probeRetractRequestedMs_ = kNoTimer;
};

}  // namespace agrirover
