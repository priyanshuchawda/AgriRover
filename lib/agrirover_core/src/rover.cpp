#include "agrirover/rover.h"

namespace agrirover {
namespace {

bool validMode(Mode mode) {
  switch (mode) {
    case Mode::Manual:
    case Mode::Autonomous:
    case Mode::Monitor:
      return true;
    default:
      return false;
  }
}

bool validMovement(Movement movement) {
  switch (movement) {
    case Movement::Stopped:
    case Movement::Forward:
    case Movement::Reverse:
    case Movement::Left:
    case Movement::Right:
      return true;
    default:
      return false;
  }
}

bool channelOk(const SensorChannel& channel, uint32_t now,
               uint32_t timeoutMs) {
  return channel.valid && fresh(now, channel.timestampMs, timeoutMs) &&
         inRange(channel.value, 0.0f, 100.0f);
}

}  // namespace

Rover::Rover(const Config& config, ISensors& sensors, IMotorDriver& motors,
             IPump& pump, IProbeServo& probe, IBuzzer& buzzer,
             IWatchdog& watchdog, ICommissioning& commissioning)
    : config_(config),
      sensors_(sensors),
      motors_(motors),
      pump_(pump),
      probe_(probe),
      buzzer_(buzzer),
      watchdog_(watchdog),
      commissioning_(commissioning),
      safety_(config_),
      autonomous_(config_) {}

bool Rover::begin(uint32_t nowMs) {
  lastUpdateMs_ = nowMs;
  telemetry_ = Telemetry{};
  arming_ = Arming::Disarmed;
  latchedFault_ = FaultCode::None;
  commissioned_ = commissioning_.actuatorsPermitted();
  linkConnected_ = false;
  lastCommandId_ = 0;
  clearPendingCommands();
  watchdogAge_.arm(nowMs);
  autonomous_.reset(nowMs);

  if (!config_.validate()) {
    enterFault(FaultCode::ConfigInvalid, nowMs);
    return false;
  }
  if (!commissioned_) {
    enterFault(FaultCode::NotCommissioned, nowMs);
    return false;
  }

  writeOutputs(ActuatorCommand{}, FaultCode::None, nowMs);
  telemetry_.mode = Mode::Monitor;
  telemetry_.autoState = AutoState::Disarmed;
  return true;
}

void Rover::clearPendingCommands() {
  requested_ = ActuatorCommand{};
  commandAge_.clear();
  telemetry_.requested = requested_;
}

void Rover::enterFault(FaultCode fault, uint32_t nowMs) {
  latchedFault_ = fault;
  telemetry_.fault = fault;
  telemetry_.faultLatched = true;
  telemetry_.mode = Mode::Fault;
  telemetry_.lastCommandRejected = true;
  arming_ = fault == FaultCode::EmergencyStop ? Arming::EmergencyStopped
                                              : Arming::FaultLatched;
  telemetry_.arming = arming_;
  clearPendingCommands();
  if (!retractRequest_.active &&
      (probe_.isDeployed() || !probe_.positionKnown())) {
    retractRequest_.arm(nowMs);
  }
  if (fault == FaultCode::EmergencyStop) {
    autonomous_.onEstop(nowMs);
  } else {
    autonomous_.onFault(nowMs);
  }
  telemetry_.autoState = autonomous_.state();
  writeOutputs(ActuatorCommand{}, fault, nowMs);
}

bool Rover::preflightOk(uint32_t nowMs) const {
  if (!commissioned_ || !config_.validate() ||
      telemetry_.faultLatched) {
    return false;
  }
  if (!probe_.positionKnown() || probe_.isDeployed()) {
    return false;
  }
  const SensorSnapshot& s = telemetry_.sensors;
  if (!channelOk(s.battery, nowMs, config_.sensorTimeoutMs) ||
      s.battery.value < config_.lowBatteryV ||
      s.battery.value > config_.batteryMaxV) {
    return false;
  }
  if (!channelOk(s.distance, nowMs, config_.sensorTimeoutMs) ||
      !channelOk(s.moisture, nowMs, config_.sensorTimeoutMs) ||
      !s.npk.valid ||
      !fresh(nowMs, s.npk.timestampMs, config_.sensorTimeoutMs)) {
    return false;
  }
  return true;
}

void Rover::arm(uint32_t nowMs) {
  if (telemetry_.faultLatched || arming_ == Arming::EmergencyStopped) {
    telemetry_.lastCommandRejected = true;
    return;
  }
  if (!preflightOk(nowMs)) {
    telemetry_.lastCommandRejected = true;
    return;
  }
  arming_ = Arming::Armed;
  telemetry_.arming = arming_;
  autonomous_.reset(nowMs);
  clearPendingCommands();
}

void Rover::disarm(uint32_t nowMs) {
  arming_ = Arming::Disarmed;
  telemetry_.arming = arming_;
  autonomous_.stop(nowMs);
  clearPendingCommands();
}

void Rover::requestEmergencyStop(uint32_t nowMs) {
  enterFault(FaultCode::EmergencyStop, nowMs);
}

void Rover::releaseEmergencyStop(uint32_t nowMs) {
  if (arming_ != Arming::EmergencyStopped) {
    telemetry_.lastCommandRejected = true;
    return;
  }
  arming_ = Arming::Disarmed;
  telemetry_.arming = arming_;
  latchedFault_ = FaultCode::None;
  telemetry_.fault = FaultCode::None;
  telemetry_.faultLatched = false;
  telemetry_.mode = Mode::Monitor;
  autonomous_.reset(nowMs);
  clearPendingCommands();
  writeOutputs(ActuatorCommand{}, FaultCode::None, nowMs);
  // Deliberately disarmed: a fresh heartbeat, explicit arm() and a fresh
  // movement command are all required before motion can resume.
}

void Rover::recover(uint32_t nowMs) {
  if (!telemetry_.faultLatched ||
      arming_ == Arming::EmergencyStopped ||
      latchedFault_ == FaultCode::EmergencyStop) {
    telemetry_.lastCommandRejected = true;
    return;
  }
  uint32_t age = 0;
  elapsedSince(nowMs, watchdogAge_, age);
  if (!config_.validate() || !commissioned_ || age > config_.watchdogTimeoutMs ||
      telemetry_.actuatorError) {
    telemetry_.lastCommandRejected = true;
    return;
  }
  latchedFault_ = FaultCode::None;
  telemetry_.fault = FaultCode::None;
  telemetry_.faultLatched = false;
  telemetry_.mode = Mode::Monitor;
  arming_ = Arming::Disarmed;
  telemetry_.arming = arming_;
  autonomous_.reset(nowMs);
  clearPendingCommands();
}

void Rover::setHeartbeat(uint32_t nowMs) {
  heartbeatAge_.arm(nowMs);
  linkConnected_ = true;
  telemetry_.linkConnected = true;
  telemetry_.heartbeatCurrent = true;
}

void Rover::setLinkConnected(bool connected, uint32_t nowMs) {
  linkConnected_ = connected;
  telemetry_.linkConnected = connected;
  if (!connected) {
    telemetry_.heartbeatCurrent = false;
    const bool wasMoving = requested_.movement != Movement::Stopped;
    clearPendingCommands();
    if (wasMoving && telemetry_.mode == Mode::Manual &&
        arming_ == Arming::Armed) {
      enterFault(FaultCode::WifiLostDuringManual, nowMs);
    }
  }
}

void Rover::updateCommandExpiry(uint32_t nowMs) {
  uint32_t heartbeatAge = 0;
  telemetry_.heartbeatCurrent =
      linkConnected_ && elapsedSince(nowMs, heartbeatAge_, heartbeatAge) &&
      heartbeatAge <= config_.linkTimeoutMs;

  uint32_t commandAge = 0;
  if (elapsedSince(nowMs, commandAge_, commandAge) &&
      commandAge > config_.linkTimeoutMs) {
    const bool active = requested_.movement != Movement::Stopped ||
                        requested_.pump || requested_.probeDeploy;
    clearPendingCommands();
    if (active) {
      enterFault(FaultCode::LinkTimeout, nowMs);
    }
  }
}

CommandResult Rover::submitCommand(const Command& command, uint32_t nowMs) {
  telemetry_.lastCommandRejected = false;

  if (command.id == 0 || command.id <= lastCommandId_ ||
      !validMode(command.mode) || !validMovement(command.movement) ||
      command.pwm > config_.maxMotorPwm) {
    telemetry_.lastCommandRejected = true;
    return CommandResult::Rejected;
  }
  lastCommandId_ = command.id;

  if (command.emergencyStop) {
    requestEmergencyStop(nowMs);
    return CommandResult::Accepted;
  }
  if (command.releaseEstop) {
    releaseEmergencyStop(nowMs);
    return telemetry_.lastCommandRejected ? CommandResult::Blocked
                                          : CommandResult::Accepted;
  }
  if (command.recover) {
    recover(nowMs);
    return telemetry_.lastCommandRejected ? CommandResult::Blocked
                                          : CommandResult::Accepted;
  }
  if (command.disarm) {
    disarm(nowMs);
    return CommandResult::Accepted;
  }
  if (command.arm) {
    arm(nowMs);
    return telemetry_.lastCommandRejected ? CommandResult::Blocked
                                          : CommandResult::Accepted;
  }

  // Selecting a mode requests no actuator action, so it is safe while
  // disarmed. The dashboard uses this to choose Manual before arming. Any
  // command that carries movement, probe deployment or a mission start still
  // requires an armed rover and is handled below.
  const bool modeOnly = command.movement == Movement::Stopped &&
                        !command.probeDeploy && !command.startMission;
  if (modeOnly && command.mode != telemetry_.mode &&
      !telemetry_.faultLatched && arming_ != Arming::EmergencyStopped &&
      telemetry_.heartbeatCurrent && linkConnected_) {
    telemetry_.mode = command.mode;
    clearPendingCommands();
    autonomous_.reset(nowMs);
    return CommandResult::Accepted;
  }

  if (telemetry_.faultLatched || arming_ != Arming::Armed ||
      !telemetry_.heartbeatCurrent || !linkConnected_) {
    telemetry_.lastCommandRejected = true;
    return CommandResult::Blocked;
  }

  if (command.mode != telemetry_.mode) {
    telemetry_.mode = command.mode;
    clearPendingCommands();
    autonomous_.reset(nowMs);
  }

  if (command.startMission) {
    if (telemetry_.mode != Mode::Autonomous) {
      telemetry_.lastCommandRejected = true;
      return CommandResult::Blocked;
    }
    autonomous_.start(nowMs);
    clearPendingCommands();
    return CommandResult::Accepted;
  }

  if (command.movement != Movement::Stopped || command.probeDeploy) {
    if (probe_.isDeployed() || !probe_.positionKnown()) {
      telemetry_.lastCommandRejected = true;
      return CommandResult::Blocked;
    }
    if (command.probeDeploy && command.movement != Movement::Stopped) {
      enterFault(FaultCode::ActuatorConflict, nowMs);
      return CommandResult::Blocked;
    }
  }

  requested_.movement = command.movement;
  requested_.motorPwm = command.pwm;
  requested_.probeDeploy = command.probeDeploy;
  requested_.pump = false;  // irrigation is autonomous-only in this milestone
  commandAge_.arm(nowMs);
  telemetry_.requested = requested_;
  return CommandResult::Accepted;
}

void Rover::update(uint32_t nowMs) {
  lastUpdateMs_ = nowMs;

  // Copy the driver snapshot verbatim: timestamps are acquired by the driver.
  SensorSnapshot snapshot = sensors_.read();
  telemetry_.sensors = snapshot;

  updateCommandExpiry(nowMs);

  AutonomousOutput autoOut;
  if (telemetry_.mode == Mode::Autonomous && arming_ == Arming::Armed &&
      !telemetry_.faultLatched) {
    autonomous_.update(nowMs, arming_, snapshot, autoOut);
    if (autonomous_.missionTimedOut()) {
      enterFault(FaultCode::MissionTimeout, nowMs);
    } else {
      // Autonomous commands are local; they do not use the remote command
      // expiration timer.
      commandAge_.clear();
      requested_.movement = autoOut.movement;
      requested_.motorPwm = autoOut.pwm;
      requested_.probeDeploy = autoOut.probeDeploy;
      requested_.pump = autoOut.pump;
      telemetry_.requested = requested_;
    }
  } else {
    requested_.pump = false;
  }

  SafetyInputs inputs;
  inputs.nowMs = nowMs;
  inputs.mode = telemetry_.mode;
  inputs.arming = arming_;
  inputs.commissioned = commissioned_;
  inputs.faultLatched = telemetry_.faultLatched;
  inputs.latchedFault = latchedFault_;
  inputs.linkConnected = linkConnected_;
  inputs.heartbeatCurrent = telemetry_.heartbeatCurrent ||
                            (telemetry_.mode == Mode::Autonomous &&
                             arming_ == Arming::Armed);
  inputs.commandAge = commandAge_;
  inputs.watchdog = watchdogAge_;
  inputs.sensors = snapshot;
  inputs.requested = requested_;
  inputs.probePositionKnown = probe_.positionKnown();
  inputs.probeDeployed = probe_.isDeployed();
  inputs.retractRequest = retractRequest_;
  inputs.pumpRuntime = pumpRuntime_;
  inputs.missionTimedOut = autonomous_.missionTimedOut();

  const FaultCode fault = safety_.evaluate(inputs);
  if (fault != FaultCode::None) {
    enterFault(fault, nowMs);
    return;
  }

  telemetry_.fault = FaultCode::None;
  telemetry_.faultLatched = false;
  latchedFault_ = FaultCode::None;
  applyOutputs(nowMs);
}

bool Rover::writeOutputs(const ActuatorCommand& desired, FaultCode fault,
                         uint32_t nowMs) {
  (void)nowMs;
  ActuatorCommand out = desired;
  out.motorPwm = out.movement == Movement::Stopped
                     ? 0u
                     : clampPwm(out.motorPwm, config_.maxMotorPwm);
  const bool buzzer = fault != FaultCode::None;

  if (fault != FaultCode::None) {
    out.movement = Movement::Stopped;
    out.motorPwm = 0;
    out.pump = false;
    if (fault == FaultCode::EmergencyStop) {
      out.probeDeploy = probe_.isDeployed();  // hold; no servo movement
    } else {
      out.probeDeploy = false;
    }
  }

  bool ok = true;
  if (!motors_.apply(out.movement, out.motorPwm)) {
    ok = false;
  }
  if (!pump_.set(out.pump)) {
    ok = false;
  }
  if (fault == FaultCode::EmergencyStop) {
    if (!probe_.hold()) {
      ok = false;
    }
  } else if (!probe_.setDeployed(out.probeDeploy)) {
    ok = false;
  }
  if (!buzzer_.set(buzzer)) {
    ok = false;
  }

  telemetry_.commanded = out;
  telemetry_.confirmed.motorsStopped = motors_.isStopped();
  telemetry_.confirmed.pumpOff = !pump_.isOn();
  telemetry_.confirmed.probeRetracted =
      probe_.positionKnown() && !probe_.isDeployed();
  if (!ok) {
    telemetry_.actuatorError = true;
  }
  return ok;
}

void Rover::applyOutputs(uint32_t nowMs) {
  ActuatorCommand out = arming_ == Arming::Armed ? requested_ : ActuatorCommand{};
  if (telemetry_.mode == Mode::Monitor) {
    out = ActuatorCommand{};
  }

  if (!out.probeDeploy &&
      (probe_.isDeployed() || !probe_.positionKnown())) {
    if (!retractRequest_.active) {
      retractRequest_.arm(nowMs);
    }
  } else {
    retractRequest_.clear();
  }

  if (!writeOutputs(out, FaultCode::None, nowMs)) {
    enterFault(FaultCode::ActuatorFailure, nowMs);
    return;
  }

  telemetry_.actuatorError = false;
  telemetry_.movement = telemetry_.commanded.movement;
  if (telemetry_.commanded.pump && !pumpRuntime_.active) {
    pumpRuntime_.arm(nowMs);
  } else if (!telemetry_.commanded.pump && pumpRuntime_.active) {
    telemetry_.lastIrrigationMs = nowMs;
    pumpRuntime_.clear();
  }
  uint32_t runtime = 0;
  if (telemetry_.commanded.pump &&
      elapsedSince(nowMs, pumpRuntime_, runtime)) {
    telemetry_.pumpRuntimeMs = runtime;
  } else {
    telemetry_.pumpRuntimeMs = 0;
  }
  telemetry_.autoState = autonomous_.state();
  telemetry_.samplesCollected = autonomous_.samples();
  telemetry_.arming = arming_;
}

void Rover::kick(uint32_t nowMs) {
  watchdogAge_.arm(nowMs);
  watchdog_.kick();
}

}  // namespace agrirover
