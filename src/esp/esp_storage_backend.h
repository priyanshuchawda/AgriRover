#pragma once

#include <cstddef>
#include <cstdint>

#include "agrirover/storage.h"

// Fixed LittleFS block backend for SampleStore. The file is created with a
// known capacity at boot; every slot write is bounded and CRC-checked by the
// portable store, so a torn write is detected and skipped on reload.
class EspSampleBackend : public agrirover::storage::IStorageBackend {
 public:
  static constexpr size_t kCapacity =
      32u * agrirover::storage::format::kSlotSize;

  bool begin();

  size_t capacityBytes() const override { return kCapacity; }
  agrirover::storage::StorageStatus read(uint32_t offset, uint8_t* destination,
                                         size_t length) override;
  agrirover::storage::StorageStatus write(uint32_t offset,
                                          const uint8_t* source,
                                          size_t length) override;
  agrirover::storage::StorageStatus erase(uint32_t offset,
                                          size_t length) override;
  agrirover::storage::StorageStatus sync() override;

 private:
  static constexpr char kPath[] = "/samples.bin";
  bool available_ = false;
  size_t fileLength_ = 0;
  uint8_t buffer_[kCapacity] = {};
};
