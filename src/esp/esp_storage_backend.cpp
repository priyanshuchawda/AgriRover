#include "esp_storage_backend.h"

#include <cstring>

#include "esp_persistence.h"

using namespace agrirover::storage;

bool EspSampleBackend::begin() {
  if (!EspPersistence::readFile(kPath, buffer_, sizeof(buffer_), fileLength_) ||
      fileLength_ != sizeof(buffer_)) {
    std::memset(buffer_, 0, sizeof(buffer_));
    available_ = EspPersistence::writeFileAtomic(kPath, buffer_,
                                                 sizeof(buffer_));
    return available_;
  }
  available_ = true;
  return true;
}

StorageStatus EspSampleBackend::read(uint32_t offset, uint8_t* destination,
                                     size_t length) {
  if (!available_ || destination == nullptr ||
      static_cast<size_t>(offset) + length > sizeof(buffer_)) {
    return StorageStatus::InvalidArgument;
  }
  std::memcpy(destination, buffer_ + offset, length);
  return StorageStatus::Ok;
}

StorageStatus EspSampleBackend::write(uint32_t offset, const uint8_t* source,
                                      size_t length) {
  if (!available_ || source == nullptr ||
      static_cast<size_t>(offset) + length > sizeof(buffer_)) {
    return StorageStatus::InvalidArgument;
  }
  std::memcpy(buffer_ + offset, source, length);
  return EspPersistence::writeFileAtomic(kPath, buffer_, sizeof(buffer_))
             ? StorageStatus::Ok
             : StorageStatus::WriteFailed;
}

StorageStatus EspSampleBackend::erase(uint32_t offset, size_t length) {
  if (!available_ ||
      static_cast<size_t>(offset) + length > sizeof(buffer_)) {
    return StorageStatus::InvalidArgument;
  }
  std::memset(buffer_ + offset, 0, length);
  return EspPersistence::writeFileAtomic(kPath, buffer_, sizeof(buffer_))
             ? StorageStatus::Ok
             : StorageStatus::EraseFailed;
}

StorageStatus EspSampleBackend::sync() {
  return available_ ? StorageStatus::Ok : StorageStatus::SyncFailed;
}
