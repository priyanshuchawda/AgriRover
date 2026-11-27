#pragma once

#include <cstddef>
#include <cstdint>

#include "agrirover/device.h"

// LittleFS-backed device persistence. All writes are bounded and atomic at
// the file level: a complete temporary file is written before it replaces the
// previous file. Secrets are never logged and never returned by the HTTP API.
class EspPersistence {
 public:
  bool begin();
  bool available() const { return available_; }

  bool loadOrCreateAuth(agrirover::DeviceAuth& auth);
  bool saveAuth(const agrirover::DeviceAuth& auth);
  bool clearAuth();

  bool loadCalibration(agrirover::DeviceCalibration& calibration);
  bool saveCalibration(const agrirover::DeviceCalibration& calibration);

  static bool readFile(const char* path, uint8_t* out, size_t capacity,
                       size_t& length);
  static bool writeFileAtomic(const char* path, const uint8_t* data,
                              size_t length);
  static bool removeFile(const char* path);

 private:
  bool available_ = false;
};
