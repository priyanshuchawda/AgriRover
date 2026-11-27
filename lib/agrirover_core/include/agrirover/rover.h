#pragma once

#include "agrirover/autonomous.h"
#include "agrirover/config.h"
#include "agrirover/interfaces.h"
#include "agrirover/safety.h"
#include "agrirover/types.h"

namespace agrirover {

// Non-blocking FSM with explicit arming, command expiration, fault latching
// and actuator confirmation. All time arrives from the caller.
class Rover {
 public:
  Rover(const Config& config, ISensors& sensors, IMotorDriver& motors,
        IPump& pump, IProbeServo& probe, IBuzzer& buzzer, IWatchdog& watchdog,
        ICommissioning& commissioning);

  bool begin(uint32_t nowMs);
  void update(uint32_t nowMs);

  CommandResult submitCommand(const Command& command, uint32_t nowMs);
  void setHeartbeat(uint32_t nowMs);
  void setLinkConnected(bool connected, uint32_t nowMs);

  void requestEmergencyStop(uint32_t nowMs);
  void releaseEmergencyStop(uint32_t nowMs);
  void recover(uint32_t nowMs);
  void arm(uint32_t nowMs);
  void disarm(uint32_t nowMs);
  void kick(uint32_t nowMs);

  const Telemetry& telemetry() const { return telemetry_; }
  const Config& config() const { return config_; }

 private:
  bool writeOutputs(const ActuatorCommand& desired, FaultCode fault,
                    uint32_t nowMs);
  void applyOutputs(uint32_t nowMs);
  void enterFault(FaultCode fault, uint32_t nowMs);
  void clearPendingCommands();
  bool preflightOk(uint32_t nowMs) const;
  void updateCommandExpiry(uint32_t nowMs);

  Config config_;
  ISensors& sensors_;
  IMotorDriver& motors_;
  IPump& pump_;
  IProbeServo& probe_;
  IBuzzer& buzzer_;
  IWatchdog& watchdog_;
  ICommissioning& commissioning_;
  SafetySupervisor safety_;
  AutonomousController autonomous_;

  Telemetry telemetry_;
  Arming arming_ = Arming::Disarmed;
  FaultCode latchedFault_ = FaultCode::None;
  bool commissioned_ = false;
  bool linkConnected_ = false;
  ActuatorCommand requested_;
  Timer commandAge_;
  Timer heartbeatAge_;
  Timer watchdogAge_;
  Timer pumpRuntime_;
  Timer retractRequest_;
  uint32_t lastCommandId_ = 0;
  uint32_t lastUpdateMs_ = 0;
};

}  // namespace agrirover
