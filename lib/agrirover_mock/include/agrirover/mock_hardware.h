#pragma once

#include "agrirover/interfaces.h"

namespace agrirover {

// Deterministic, side-effect-free hardware doubles. No randomness, no delays.

class MockSensors : public ISensors {
 public:
  SensorSnapshot next;
  uint32_t reads = 0;

  SensorSnapshot read() override {
    ++reads;
    return next;
  }
};

class MockMotorDriver : public IMotorDriver {
 public:
  Movement movement = Movement::Stopped;
  uint8_t pwm = 0;
  uint32_t calls = 0;
  bool forceFailure = false;

  bool apply(Movement requested, uint8_t requestedPwm) override {
    ++calls;
    if (forceFailure) {
      return false;
    }
    movement = requested;
    pwm = requestedPwm;
    return true;
  }
};

class MockPump : public IPump {
 public:
  bool state = false;
  uint32_t calls = 0;

  bool set(bool on) override {
    ++calls;
    state = on;
    return true;
  }
};

class MockProbeServo : public IProbeServo {
 public:
  bool deployed = false;
  bool known = true;
  bool forceFailure = false;

  // `known` models external limit-switch feedback and is deliberately not
  // changed by the command, so retract failures can be simulated.
  bool setDeployed(bool requested) override {
    if (forceFailure) {
      return false;
    }
    deployed = requested;
    return true;
  }

  bool positionKnown() const override { return known; }
  bool isDeployed() const override { return deployed; }
};

class MockBuzzer : public IBuzzer {
 public:
  bool state = false;

  bool set(bool on) override {
    state = on;
    return true;
  }
};

class MockWatchdog : public IWatchdog {
 public:
  uint32_t kicks = 0;

  void kick() override { ++kicks; }
};

}  // namespace agrirover
