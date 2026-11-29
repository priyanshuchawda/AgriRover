#pragma once

#include <cstdint>

#include "agrirover/rover.h"
#include "command_sequence.h"

// Blynk Cloud transport for bounded, validated manual Rover commands.
// This layer does not access GPIO or bypass Rover safety/commissioning.
class BlynkControl {
 public:
  BlynkControl(agrirover::Rover& rover, uint32_t& commandSequence);

  bool begin();
  void loop(uint32_t nowMs);

  void setMovement(int value);
  void setPwm(int value);
  void setArm(bool enabled);
  void setEmergencyStop(bool enabled);
  void releaseEmergencyStop(bool enabled);

 private:
  void submit(bool arm = false, bool disarm = false,
              bool emergencyStop = false, bool releaseEstop = false);

  agrirover::Rover& rover_;
  uint32_t nextConnectMs_ = 0;
  uint32_t& commandSequence_;
  uint32_t lastHeartbeatMs_ = 0;
  agrirover::Movement movement_ = agrirover::Movement::Stopped;
  uint8_t pwm_ = 0;
  bool enabled_ = false;
  bool wasConnected_ = false;
};
