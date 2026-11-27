#pragma once

#include "agrirover/types.h"

namespace agrirover {

// Portable hardware boundaries. Implementations may be deterministic mocks,
// a simulation bridge, or (only after commissioning) real ESP8266 drivers.
// No Arduino.h include is allowed in this library.

class ISensors {
 public:
  virtual ~ISensors() = default;
  // The driver supplies real acquisition timestamps; the core never rewrites
  // them with the current time.
  virtual SensorSnapshot read() = 0;
};

class IMotorDriver {
 public:
  virtual ~IMotorDriver() = default;
  virtual bool apply(Movement movement, uint8_t pwm) = 0;
  virtual bool isStopped() const = 0;
};

class IPump {
 public:
  virtual ~IPump() = default;
  virtual bool set(bool on) = 0;
  virtual bool isOn() const = 0;
};

class IProbeServo {
 public:
  virtual ~IProbeServo() = default;
  virtual bool setDeployed(bool deployed) = 0;
  virtual bool hold() = 0;  // emergency stop: no servo movement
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

// Real actuation requires explicit commissioning, not just a valid config.
class ICommissioning {
 public:
  virtual ~ICommissioning() = default;
  virtual bool actuatorsPermitted() const = 0;
};

}  // namespace agrirover
