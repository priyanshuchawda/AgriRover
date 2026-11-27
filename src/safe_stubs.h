#pragma once

#include "agrirover/interfaces.h"

// These stubs intentionally perform no physical I/O. Real ESP8266 drivers are
// not enabled until pin assignments and electrical ratings are verified.
class NullSensors : public agrirover::ISensors {
 public:
  agrirover::SensorSnapshot read() override {
    return agrirover::SensorSnapshot{};
  }
};

class NullMotorDriver : public agrirover::IMotorDriver {
 public:
  bool apply(agrirover::Movement, uint8_t) override { return false; }
};

class NullPump : public agrirover::IPump {
 public:
  bool set(bool) override { return false; }
};

class NullProbeServo : public agrirover::IProbeServo {
 public:
  bool setDeployed(bool) override { return false; }
  bool positionKnown() const override { return false; }
  bool isDeployed() const override { return false; }
};

class NullBuzzer : public agrirover::IBuzzer {
 public:
  bool set(bool) override { return false; }
};
