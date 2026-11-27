#pragma once

#include "agrirover/interfaces.h"

namespace agrirover {

// Deterministic hardware doubles. No randomness, no delays, no hidden state.
// Feedback methods report exactly what the mock believes is physically true.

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

  bool isStopped() const override { return movement == Movement::Stopped; }
};

class MockPump : public IPump {
 public:
  bool state = false;
  uint32_t calls = 0;
  bool forceFailure = false;

  bool set(bool on) override {
    ++calls;
    if (forceFailure) {
      return false;
    }
    state = on;
    return true;
  }

  bool isOn() const override { return state; }
};

class MockProbeServo : public IProbeServo {
 public:
  bool deployed = false;
  bool known = true;
  bool forceFailure = false;
  bool jammed = false;  // command accepted, physical position unchanged
  uint32_t holdCalls = 0;

  // `known` models external limit feedback and is not fabricated by a command.
  bool setDeployed(bool requested) override {
    if (forceFailure) {
      return false;
    }
    if (!jammed) {
      deployed = requested;
    }
    return true;
  }

  bool hold() override {
    ++holdCalls;
    return !forceFailure;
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

class MockCommissioning : public ICommissioning {
 public:
  bool permitted = true;

  bool actuatorsPermitted() const override { return permitted; }
};

}  // namespace agrirover
