#include "agrirover/storage.h"

namespace agrirover {
namespace storage {
namespace format {

uint32_t crc32(const uint8_t* data, std::size_t length) noexcept {
  uint32_t crc = 0xFFFFFFFFu;
  if (data == nullptr) return 0u;
  for (std::size_t i = 0; i < length; ++i) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; ++bit) {
      const uint32_t mask = (crc & 1u) != 0u ? 0xEDB88320u : 0u;
      crc = (crc >> 1) ^ mask;
    }
  }
  return crc ^ 0xFFFFFFFFu;
}

}  // namespace format
}  // namespace storage
}  // namespace agrirover
