#pragma once

#include "agrirover/types.h"

namespace agrirover {

// Portable hardware boundaries. Implementations may be deterministic mocks,
// a simulator, or (only after verification) real ESP8266 drivers.
// No Arduino.h include is allowed in this library.

class ISensors {
 public:
  virtual ~ISensors() = default;
  virtual SensorSnapshot read() = 0;
};

class IMotorDriver {
 public:
  virtual ~IMotorDriver() = default;
  virtual bool apply(Movement movement, uint8_t pwm) = 0;
};

class IPump {
 public:
  virtual ~IPump() = default;
  virtual bool set(bool on) = 0;
};

class IProbeServo {
 public:
  virtual ~IProbeServo() = default;
  virtual bool setDeployed(bool deployed) = 0;
  virtual bool positionKnown() const = 0;
  virtual bool isDeployed() const = 0;
};

class IBuzzer {
 public:
  virtual ~IBuzzer() = default;
  virtual bool set(bool on) = 0;
};

class IWatchdog {
 public:
  virtual ~IWatchdog() = default;
  virtual void kick() = 0;
};

}  // namespace agrirover
