#include "agrirover/rover.h"

namespace agrirover {
namespace {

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

}  // namespace

Rover::Rover(const Config& config, ISensors& sensors, IMotorDriver& motors,
             IPump& pump, IProbeServo& probe, IBuzzer& buzzer,
             IWatchdog& watchdog)
    : config_(config),
      sensors_(sensors),
      motors_(motors),
      pump_(pump),
      probe_(probe),
      buzzer_(buzzer),
      watchdog_(watchdog),
      safety_(config_) {}

bool Rover::begin(uint32_t nowMs) {
  lastUpdateMs_ = nowMs;
  lastWatchdogKickMs_ = nowMs;
  lastValidDistanceMs_ = nowMs;
  pumpStartMs_ = kNoTimer;
  lastIrrigationEndMs_ = kNoTimer;
  probeRetractRequestedMs_ = kNoTimer;
  retractPending_ = false;
  telemetry_ = Telemetry{};

  if (!config_.validate()) {
    telemetry_.fault = FaultCode::ConfigInvalid;
    telemetry_.mode = Mode::Fault;
    applyOutputs(FaultCode::ConfigInvalid, Movement::Stopped, false, false,
                 nowMs);
    return false;
  }

  telemetry_.mode = Mode::Monitor;
  applyOutputs(FaultCode::None, Movement::Stopped, false, false, nowMs);
  return true;
}

void Rover::update(uint32_t nowMs) {
  lastUpdateMs_ = nowMs;

  SensorSnapshot sensors = sensors_.read();
  sensors.timestampMs = nowMs;
  telemetry_.sensors = sensors;

  if (sensors.distanceValid) {
    lastValidDistanceMs_ = nowMs;
  }

  if (retractPending_ && probeRetractRequestedMs_ == kNoTimer) {
    probeRetractRequestedMs_ = nowMs;
  }
  if (retractPending_ && probe_.positionKnown() && !probe_.isDeployed()) {
    retractPending_ = false;
    probeRetractRequestedMs_ = kNoTimer;
  }

  Movement desired = Movement::Stopped;
  bool pumpWanted = false;

  if (requestedMode_ == Mode::Manual) {
    desired = desiredMovement_;
  } else if (requestedMode_ == Mode::Autonomous) {
    // Navigation output is supplied by setDesiredMovement(); the autonomous
    // irrigation policy is evaluated here. Stationary sampling is enforced by
    // the probe interlock in computeOutputs().
    desired = desiredMovement_;
    computeIrrigation(nowMs, sensors, pumpWanted);
  }

  SafetyInputs inputs;
  inputs.nowMs = nowMs;
  inputs.mode = requestedMode_;
  inputs.desired = desired;
  inputs.linkConnected = linkConnected_ || requestedMode_ != Mode::Manual;
  inputs.sensors = sensors;
  inputs.probeDeployed = probe_.isDeployed();
  inputs.probePositionKnown = probe_.positionKnown();
  inputs.pumpCommanded = pumpWanted || pumpStartMs_ != kNoTimer;
  inputs.pumpStartMs = pumpStartMs_;
  inputs.lastValidDistanceMs = lastValidDistanceMs_;
  inputs.lastWatchdogKickMs = lastWatchdogKickMs_;
  inputs.probeRetractRequestedMs = probeRetractRequestedMs_;
  inputs.estopLatched = estopLatched_;

  const FaultCode fault = safety_.evaluate(inputs);

  if (fault != FaultCode::None) {
    telemetry_.fault = fault;
    telemetry_.mode = Mode::Fault;
    applyOutputs(fault, Movement::Stopped, false, false, nowMs);
    return;
  }

  telemetry_.fault = FaultCode::None;
  telemetry_.mode = requestedMode_;
  applyOutputs(FaultCode::None, desired, pumpWanted, probeDeployRequested_,
               nowMs);
}

void Rover::computeIrrigation(uint32_t nowMs, const SensorSnapshot& sensors,
                              bool& pumpWanted) const {
  pumpWanted = false;
  if (!sensors.moistureValid) {
    return;
  }

  if (pumpStartMs_ != kNoTimer) {
    if (sensors.moisturePct >= config_.moistureTargetPct ||
        elapsedSince(nowMs, pumpStartMs_) >= config_.irrigationNominalMs) {
      return;  // stop: target reached or adaptive nominal duration elapsed
    }
    pumpWanted = true;
    return;
  }

  if (elapsedSince(nowMs, lastIrrigationEndMs_) <
      config_.irrigationCooldownMs) {
    return;
  }
  if (sensors.moisturePct <
      config_.moistureTargetPct - config_.moistureHysteresisPct) {
    pumpWanted = true;
  }
}

void Rover::applyOutputs(FaultCode fault, Movement desired, bool pumpWanted,
                         bool probeWanted, uint32_t nowMs) {
  const bool allowMovement = fault == FaultCode::None &&
                             requestedMode_ != Mode::Monitor &&
                             !probe_.isDeployed();
  const Movement movement = allowMovement ? desired : Movement::Stopped;
  const uint8_t pwm = movement == Movement::Stopped
                          ? 0u
                          : clampPwm(requestedPwm_, config_.maxMotorPwm);
  const bool pump = fault == FaultCode::None && pumpWanted;
  const bool probe = fault == FaultCode::None && probeWanted;
  const bool buzzer = fault != FaultCode::None;

  bool healthy = true;
  if (!motors_.apply(movement, pwm)) {
    healthy = false;
  }
  if (!pump_.set(pump)) {
    healthy = false;
  }
  if (!probe_.setDeployed(probe)) {
    healthy = false;
  }
  if (!buzzer_.set(buzzer)) {
    healthy = false;
  }
  telemetry_.actuatorError = !healthy;

  telemetry_.movement = movement;
  telemetry_.actuators.movement = movement;
  telemetry_.actuators.motorPwm = pwm;
  telemetry_.actuators.pump = pump;
  telemetry_.actuators.probeDeploy = probe;
  telemetry_.actuators.buzzer = buzzer;

  if (pump && pumpStartMs_ == kNoTimer) {
    pumpStartMs_ = nowMs;
  } else if (!pump && pumpStartMs_ != kNoTimer) {
    pumpStartMs_ = kNoTimer;
    lastIrrigationEndMs_ = nowMs;
  }
  telemetry_.pumpRuntimeMs =
      pump ? elapsedSince(nowMs, pumpStartMs_) : 0u;
  if (lastIrrigationEndMs_ != kNoTimer) {
    telemetry_.lastIrrigationMs = lastIrrigationEndMs_;
  }
}

void Rover::setMode(Mode mode) {
  if (mode == Mode::Fault || telemetry_.fault != FaultCode::None) {
    telemetry_.lastCommandRejected = true;
    return;
  }
  requestedMode_ = mode;
}

void Rover::setDesiredMovement(Movement movement) {
  if (!validMovement(movement)) {
    telemetry_.lastCommandRejected = true;
    return;
  }
  desiredMovement_ = movement;
}

void Rover::setMotorPwm(uint8_t pwm) {
  requestedPwm_ = pwm;
}

void Rover::setProbeDeployed(bool deployed) {
  probeDeployRequested_ = deployed;
  if (!deployed && probe_.isDeployed()) {
    retractPending_ = true;
    if (probeRetractRequestedMs_ == kNoTimer) {
      probeRetractRequestedMs_ = lastUpdateMs_;
    }
  }
  if (deployed) {
    retractPending_ = false;
    probeRetractRequestedMs_ = kNoTimer;
  }
}

void Rover::setLinkConnected(bool connected) {
  linkConnected_ = connected;
}

void Rover::requestEmergencyStop() {
  estopLatched_ = true;
  telemetry_.fault = FaultCode::EmergencyStop;
  telemetry_.mode = Mode::Fault;
  applyOutputs(FaultCode::EmergencyStop, Movement::Stopped, false, false,
               lastUpdateMs_);
}

void Rover::releaseEmergencyStop() {
  estopLatched_ = false;
  clearFault();
}

void Rover::clearFault() {
  if (estopLatched_) {
    return;
  }
  telemetry_.fault = FaultCode::None;
  if (telemetry_.mode == Mode::Fault) {
    telemetry_.mode = requestedMode_;
  }
}

void Rover::kick(uint32_t nowMs) {
  lastWatchdogKickMs_ = nowMs;
  watchdog_.kick();
}

}  // namespace agrirover
