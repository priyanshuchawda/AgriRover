#pragma once

#include <cstddef>
#include <cstdint>

#include "agrirover/device.h"
#include "agrirover/rover.h"
#include "agrirover/storage.h"
#include "esp_storage_backend.h"

// Converts Rover telemetry into bounded persistent sample records and exposes
// recent history/CSV to the embedded HTTP transport. Position fields are
// explicitly zero until wheel encoders or a verified speed calibration exist.
class EspHistorySource : public agrirover::IHistorySource {
 public:
  explicit EspHistorySource(agrirover::DeviceAuth& auth);

  bool begin();
  void observe(const agrirover::Telemetry& telemetry, uint32_t nowMs);

  uint32_t count() const override;
  size_t recentJson(char* out, size_t capacity) override;
  size_t csv(char* out, size_t capacity) override;

 private:
  agrirover::DeviceAuth& auth_;
  EspSampleBackend backend_;
  agrirover::storage::SampleStoreConfig config_;
  agrirover::storage::SampleStore<32u> store_;
  uint32_t lastSampleCount_ = 0;
  uint32_t lastPumpRuntimeMs_ = 0;
};
