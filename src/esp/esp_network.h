#pragma once

#include <cstddef>
#include <cstdint>

#include "agrirover/device.h"
#include "agrirover/rover.h"

// Non-blocking Wi-Fi manager. An AP is always available for provisioning;
// station mode is optional and uses credentials supplied through the
// authenticated API. The AP password is the runtime setup key, printed once
// on the serial console and never returned over HTTP.
class EspNetwork {
 public:
  EspNetwork(agrirover::DeviceAuth& auth, agrirover::Rover& rover);

  bool begin(uint32_t nowMs);
  void loop(uint32_t nowMs);
  void applyCredentials(uint32_t nowMs);

  static bool stationConnected();
  const char* apSsid() const { return apSsid_; }
  const char* apPassword() const { return auth_.setupKey(); }

 private:
  void applyLinkState(uint32_t nowMs);
  void attemptStation(uint32_t nowMs);

  agrirover::DeviceAuth& auth_;
  agrirover::Rover& rover_;
  char apSsid_[20] = {};
  uint32_t nextAttemptMs_ = 0;
  bool stationConfigured_ = false;
  bool lastLink_ = false;
};
