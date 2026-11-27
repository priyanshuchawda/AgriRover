#pragma once

// Portable, hardware-independent bounded persistence for soil samples.
//
// Design guarantees:
//  * C++17, no Arduino.h, no board headers, no filesystem APIs.
//  * No dynamic allocation; every buffer has a compile-time bound.
//  * Time is always supplied by the caller (no hidden clock reads).
//  * One fixed-size slot per record; writes are append-only apart from an
//    explicit rotation of the oldest slot.
//  * A torn/invalid slot is never trusted; valid history elsewhere survives.
//
// Wire layout (all integers little-endian, 80 bytes per slot):
//   offset  size  field
//   0       4     magic ("AGR1" bytes)
//   4       2     format version (1)
//   6       2     record size (80)
//   8       4     sequence number (internal, wraps modulo 2^32)
//   12      4     SampleRecord::id
//   16      4     SampleRecord::deviceTimeMs
//   20      1     wallClockValid (0 or 1)
//   21      3     reserved, must be zero
//   24      8     SampleRecord::wallClockEpochMs (signed)
//   32      4     SampleRecord::estimatedX (IEEE-754 binary32 bits)
//   36      4     SampleRecord::estimatedY (IEEE-754 binary32 bits)
//   40      1     moistureValid (0 or 1)
//   41      1     npkValid (0 or 1)
//   42      1     temperatureValid (0 or 1)
//   43      1     reserved, must be zero
//   44      2     nitrogen
//   46      2     phosphorus
//   48      2     potassium
//   50      4     moisturePct (IEEE-754 binary32 bits)
//   54      4     temperatureC (IEEE-754 binary32 bits)
//   58      4     irrigationMs
//   62      14    reserved, must be zero
//   76      4     CRC32 over bytes [0, 76)
//
// Full 0x00 and full 0xFF slots are treated as empty, not corrupt.

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>

namespace agrirover {
namespace storage {

// Fixed, published wire-format constants. Tests/adapters may use these to
// size buffers or to recognise the format; they are not configuration knobs.
namespace format {

inline constexpr std::size_t kSlotSize = 80u;
inline constexpr std::size_t kPayloadSize = 76u;
inline constexpr uint32_t kMagic = 0x31424741u;  // bytes 'A','G','R','1'
inline constexpr uint16_t kVersion = 1u;

// Standard CRC-32 (IEEE 802.3): reflected polynomial 0xEDB88320,
// initial/final XOR 0xFFFFFFFF. Deterministic and table-free.
uint32_t crc32(const uint8_t* data, std::size_t length) noexcept;

}  // namespace format

static_assert(sizeof(float) == 4u, "storage wire format requires binary32 float");

// Backend-level result codes. A backend never interprets sample semantics.
enum class StorageStatus : uint8_t {
  Ok = 0,
  InvalidArgument,
  ReadFailed,
  WriteFailed,
  EraseFailed,
  SyncFailed,
  Unsupported,
  Busy,
  Full
};

// High-level result codes returned by SampleStore.
enum class StoreStatus : uint8_t {
  Ok = 0,
  NotLoaded,     // call load()/begin() first
  InvalidSample, // non-finite/out-of-range values or impossible flags
  BackendError,  // see lastBackendStatus()
  StorageFull,   // backend too small, or no writable slot exists
  RateLimited,   // write budget denied the append
  BufferTooSmall // CSV buffer cannot hold a complete document
};

// Bounded block-storage boundary. Offsets/lengths are always checked against
// capacityBytes(). No stream, file, or filesystem concept is exposed.
class IStorageBackend {
 public:
  virtual ~IStorageBackend() = default;

  // Total number of bytes available to the store.
  virtual std::size_t capacityBytes() const = 0;

  // All three operations must be bounded by capacityBytes(). A partial read
  // is a failure, not a successful short read.
  virtual StorageStatus read(uint32_t offset, uint8_t* destination,
                             std::size_t length) = 0;
  virtual StorageStatus write(uint32_t offset, const uint8_t* source,
                              std::size_t length) = 0;

  // erase() is optional: Unsupported means "erasure is implicit" and is
  // treated as non-fatal. Partial erasure must be reported as a failure.
  virtual StorageStatus erase(uint32_t offset, std::size_t length) = 0;

  // sync() is optional in the same way as erase(). It is called after a
  // successful slot write before the record becomes visible in memory.
  virtual StorageStatus sync() = 0;
};

// All fields required by the AgriRover soil-sample schema. Invalid channels
// carry zero in their value fields after normalisation, so a corrupt valid
// flag can never smuggle arbitrary bytes into CSV output.
struct SampleRecord {
  uint32_t id = 0;
  uint32_t deviceTimeMs = 0;  // monotonically supplied by the rover clock
  bool wallClockValid = false;
  int64_t wallClockEpochMs = 0;  // Unix ms; distinct from deviceTimeMs
  float estimatedX = 0.0f;
  float estimatedY = 0.0f;
  bool moistureValid = false;
  float moisturePct = 0.0f;
  bool npkValid = false;
  uint16_t nitrogen = 0;
  uint16_t phosphorus = 0;
  uint16_t potassium = 0;
  bool temperatureValid = false;
  float temperatureC = 0.0f;
  uint32_t irrigationMs = 0;
};

// Returns true when the record is safe to persist. Coordinates must always be
// finite; moisturePct must be finite and within [0, 100] when valid;
// temperatureC must be finite when valid. wallClockEpochMs may be any int64.
bool isValidSample(const SampleRecord& sample) noexcept;

// Returns a copy with invalid channel values zeroed and negative zero
// canonicalised to positive zero. Never changes validity flags.
SampleRecord normalizedSample(const SampleRecord& sample) noexcept;

// Internal little-endian codecs and deterministic numeric formatting.
// Exposed in the header only so the SampleStore template can use them.
namespace detail {

inline uint16_t getU16LE(const uint8_t* p) {
  return static_cast<uint16_t>(static_cast<uint16_t>(p[0]) |
                               static_cast<uint16_t>(
                                   static_cast<uint16_t>(p[1]) << 8));
}

inline uint32_t getU32LE(const uint8_t* p) {
  uint32_t value = 0;
  for (size_t i = 0; i < 4u; ++i) {
    value |= static_cast<uint32_t>(p[i]) << (8u * i);
  }
  return value;
}

inline uint64_t getU64LE(const uint8_t* p) {
  uint64_t value = 0;
  for (size_t i = 0; i < 8u; ++i) {
    value |= static_cast<uint64_t>(p[i]) << (8u * i);
  }
  return value;
}

// Explicit signed decode avoids implementation-defined uint64 -> int64 casts.
inline int64_t getI64LE(const uint8_t* p) {
  const uint64_t raw = getU64LE(p);
  const uint64_t positiveMax =
      static_cast<uint64_t>(std::numeric_limits<int64_t>::max());
  if (raw <= positiveMax) return static_cast<int64_t>(raw);
  const uint64_t magnitude = (~raw) + 1u;
  if (magnitude == positiveMax + 1u) {
    return std::numeric_limits<int64_t>::min();
  }
  return -static_cast<int64_t>(magnitude);
}

inline void putU16LE(uint8_t* p, uint16_t value) {
  p[0] = static_cast<uint8_t>(value & 0xFFu);
  p[1] = static_cast<uint8_t>((value >> 8) & 0xFFu);
}

inline void putU32LE(uint8_t* p, uint32_t value) {
  for (size_t i = 0; i < 4u; ++i) {
    p[i] = static_cast<uint8_t>((value >> (8u * i)) & 0xFFu);
  }
}

inline void putU64LE(uint8_t* p, uint64_t value) {
  for (size_t i = 0; i < 8u; ++i) {
    p[i] = static_cast<uint8_t>((value >> (8u * i)) & 0xFFu);
  }
}

inline float getF32LE(const uint8_t* p) {
  const uint32_t bits = getU32LE(p);
  float value = 0.0f;
  std::memcpy(&value, &bits, sizeof value);
  return value;
}

inline void putF32LE(uint8_t* p, float value) {
  uint32_t bits = 0;
  std::memcpy(&bits, &value, sizeof bits);
  putU32LE(p, bits);
}

// Numeric-only formatter: no locale-dependent separators, no exponent,
// no scientific notation, and no characters that could alter CSV structure.
inline size_t formatFloat(float value, char* output, size_t capacity) {
  if (capacity == 0u) return 0u;
  char raw[64];
  int written = 0;
  if (std::isfinite(value)) {
    if (value == 0.0f) value = 0.0f;  // canonicalise -0.0
    written =
        std::snprintf(raw, sizeof raw, "%.3f", static_cast<double>(value));
  }
  if (written <= 0 || static_cast<size_t>(written) >= sizeof raw) {
    output[0] = '0';
    if (capacity > 1u) output[1] = '\0';
    return 1u;
  }
  size_t length = 0;
  for (size_t i = 0; raw[i] != '\0' && length + 1u < capacity; ++i) {
    const char c = raw[i];
    if ((c >= '0' && c <= '9') || c == '-' || c == '.') {
      output[length++] = c;
    } else if (c == ',') {
      output[length++] = '.';  // locale with decimal comma
    }
  }
  if (length == 0u) {
    output[0] = '0';
    if (capacity > 1u) output[1] = '\0';
    return 1u;
  }
  output[length] = '\0';
  return length;
}

}  // namespace detail

// Caller-supplied write budget. All limits are applied to successful appends
// and use explicit nowMs values. A zero field disables that limit.
struct WriteBudget {
  uint32_t minAppendIntervalMs = 0;
  uint32_t maxAppendsPerWindow = 0;
  uint32_t windowMs = 0;
};

struct SampleStoreConfig {
  WriteBudget budget{};
};

inline constexpr std::size_t kDefaultSampleStoreCapacity = 32u;

// Fixed-capacity ring of sample records backed by IStorageBackend.
//
// Rotation policy (deterministic):
//   1. Prefer an empty slot.
//   2. Otherwise prefer a corrupt/torn slot, recovering it in place.
//   3. Otherwise overwrite the oldest valid slot (sequence order).
// This means a torn write is skipped and the following append never overwrites
// unrelated valid history while a free or corrupt slot exists.
//
// Sequences use 32-bit serial-number comparison. Callers should not expect a
// new sequence to be larger in ordinary integer terms after wraparound.
template <std::size_t Capacity = kDefaultSampleStoreCapacity>
class SampleStore {
  static_assert(Capacity > 0u, "SampleStore capacity must be non-zero");

 public:
  static constexpr std::size_t capacity = Capacity;
  static constexpr std::size_t slotSize = format::kSlotSize;
  static constexpr std::size_t requiredBytes = Capacity * format::kSlotSize;

  explicit SampleStore(IStorageBackend& backend,
                       const SampleStoreConfig& config = SampleStoreConfig{})
      : backend_(backend), config_(config) {}

  // load() reads and validates every slot, skips corrupt/partial ones, and
  // sorts valid records by sequence. begin() is an alias for load().
  StoreStatus begin() { return load(); }
  StoreStatus load();

  // Validates and writes one sample. nowMs drives the write budget.
  StoreStatus append(const SampleRecord& sample, uint32_t nowMs);

  // Erases all owned slots and resets the in-memory view. The write budget is
  // unchanged; call resetWriteBudget() separately if desired.
  StoreStatus clear();

  size_t count() const { return count_; }
  bool empty() const { return count_ == 0u; }
  bool full() const { return count_ == Capacity; }
  bool isLoaded() const { return loaded_; }

  // Index 0 is the oldest valid record in chronological (sequence) order.
  bool get(size_t index, SampleRecord& out) const;
  size_t copyAll(SampleRecord* out, size_t outCapacity) const;

  uint32_t nextSequence() const { return nextSequence_; }
  size_t corruptSlotsSkipped() const { return corruptSlots_; }
  StorageStatus lastBackendStatus() const { return lastBackend_; }

  const WriteBudget& writeBudget() const { return config_.budget; }
  bool writeBudgetAllows(uint32_t nowMs) const;
  void resetWriteBudget(uint32_t nowMs);

  // Exact byte count (excluding the terminating NUL) needed for writeCsv().
  // When includeHeader is false only data rows are counted.
  size_t csvSize(bool includeHeader = true) const;

  // Writes a complete CSV document into a caller-provided buffer and NUL
  // terminates it. Returns bytes written (excluding NUL). If the buffer is
  // too small, returns 0 and leaves an empty string: partial rows are never
  // emitted. All fields are numerically formatted, so no quoting or escaping
  // of caller text is possible or required.
  size_t writeCsv(char* buffer, size_t bufferSize,
                  bool includeHeader = true) const;

 private:
  enum class SlotState : uint8_t { Empty = 0, Valid, Corrupt };

  struct Decoded {
    uint32_t sequence = 0;
    SampleRecord sample{};
  };

  IStorageBackend& backend_;
  SampleStoreConfig config_;
  std::array<SampleRecord, Capacity> records_{};
  std::array<uint32_t, Capacity> sequences_{};
  std::array<uint32_t, Capacity> slotSequences_{};
  std::array<SlotState, Capacity> slotStates_{};
  size_t count_ = 0;
  size_t corruptSlots_ = 0;
  uint32_t nextSequence_ = 1u;
  bool loaded_ = false;
  StorageStatus lastBackend_ = StorageStatus::Ok;

  bool hasAppend_ = false;
  uint32_t lastAppendMs_ = 0;
  uint32_t windowStartMs_ = 0;
  uint32_t appendsInWindow_ = 0;

  static bool timeBefore(uint32_t a, uint32_t b) {
    return a != b && ((a - b) & 0x80000000u) != 0u;
  }

  static bool sequenceLess(uint32_t a, uint32_t b) {
    return a != b && ((a - b) & 0x80000000u) != 0u;
  }

  static StoreStatus fromBackend(StorageStatus status) {
    return status == StorageStatus::Full ? StoreStatus::StorageFull
                                         : StoreStatus::BackendError;
  }

  uint32_t slotOffset(size_t index) const {
    return static_cast<uint32_t>(index * format::kSlotSize);
  }

  bool capacityOk() const {
    return backend_.capacityBytes() >= requiredBytes;
  }

  static bool isBlank(const std::array<uint8_t, format::kSlotSize>& bytes) {
    bool allZero = true;
    bool allOnes = true;
    for (uint8_t byte : bytes) {
      if (byte != 0u) allZero = false;
      if (byte != 0xFFu) allOnes = false;
    }
    return allZero || allOnes;
  }

  static bool reservedCorrupt(
      const std::array<uint8_t, format::kSlotSize>& bytes) {
    if (bytes[21] != 0u || bytes[22] != 0u || bytes[23] != 0u ||
        bytes[43] != 0u) {
      return true;
    }
    for (std::size_t i = 62u; i < format::kPayloadSize; ++i) {
      if (bytes[i] != 0u) return true;
    }
    return false;
  }

  static bool decodeSlot(const std::array<uint8_t, format::kSlotSize>& bytes,
                         SlotState& state, Decoded& out) {
    state = SlotState::Corrupt;
    if (isBlank(bytes)) {
      state = SlotState::Empty;
      return false;
    }

    const uint8_t* p = bytes.data();
    if (detail::getU32LE(p) != format::kMagic) return false;
    if (detail::getU16LE(p + 4) != format::kVersion) return false;
    if (detail::getU16LE(p + 6) != format::kSlotSize) return false;
    if (reservedCorrupt(bytes)) return false;
    if (detail::getU32LE(p + format::kPayloadSize) !=
        format::crc32(p, format::kPayloadSize)) {
      return false;
    }
    if (p[20] > 1u || p[40] > 1u || p[41] > 1u || p[42] > 1u) return false;

    Decoded decoded;
    decoded.sequence = detail::getU32LE(p + 8);
    decoded.sample.id = detail::getU32LE(p + 12);
    decoded.sample.deviceTimeMs = detail::getU32LE(p + 16);
    decoded.sample.wallClockValid = p[20] == 1u;
    decoded.sample.wallClockEpochMs = detail::getI64LE(p + 24);
    decoded.sample.estimatedX = detail::getF32LE(p + 32);
    decoded.sample.estimatedY = detail::getF32LE(p + 36);
    decoded.sample.moistureValid = p[40] == 1u;
    decoded.sample.npkValid = p[41] == 1u;
    decoded.sample.temperatureValid = p[42] == 1u;
    decoded.sample.nitrogen = detail::getU16LE(p + 44);
    decoded.sample.phosphorus = detail::getU16LE(p + 46);
    decoded.sample.potassium = detail::getU16LE(p + 48);
    decoded.sample.moisturePct = detail::getF32LE(p + 50);
    decoded.sample.temperatureC = detail::getF32LE(p + 54);
    decoded.sample.irrigationMs = detail::getU32LE(p + 58);

    if (!isValidSample(decoded.sample)) return false;
    out = decoded;
    state = SlotState::Valid;
    return true;
  }

  static std::array<uint8_t, format::kSlotSize> encodeSlot(
      uint32_t sequence, const SampleRecord& sample) {
    std::array<uint8_t, format::kSlotSize> bytes{};
    uint8_t* p = bytes.data();

    detail::putU32LE(p, format::kMagic);
    detail::putU16LE(p + 4, format::kVersion);
    detail::putU16LE(p + 6, static_cast<uint16_t>(format::kSlotSize));
    detail::putU32LE(p + 8, sequence);
    detail::putU32LE(p + 12, sample.id);
    detail::putU32LE(p + 16, sample.deviceTimeMs);
    p[20] = sample.wallClockValid ? 1u : 0u;
    detail::putU64LE(p + 24, static_cast<uint64_t>(sample.wallClockEpochMs));
    detail::putF32LE(p + 32, sample.estimatedX);
    detail::putF32LE(p + 36, sample.estimatedY);
    p[40] = sample.moistureValid ? 1u : 0u;
    p[41] = sample.npkValid ? 1u : 0u;
    p[42] = sample.temperatureValid ? 1u : 0u;
    detail::putU16LE(p + 44, sample.nitrogen);
    detail::putU16LE(p + 46, sample.phosphorus);
    detail::putU16LE(p + 48, sample.potassium);
    detail::putF32LE(p + 50, sample.moisturePct);
    detail::putF32LE(p + 54, sample.temperatureC);
    detail::putU32LE(p + 58, sample.irrigationMs);
    // Reserved bytes 21, 22, 23, 43 and 62..75 are already zero.
    detail::putU32LE(p + format::kPayloadSize,
                     format::crc32(p, format::kPayloadSize));
    return bytes;
  }

  static void insertSorted(uint32_t sequence, const SampleRecord& sample,
                           SampleRecord* samples, uint32_t* sequences,
                           size_t& count) {
    if (count >= Capacity) return;
    size_t position = count;
    for (size_t i = 0; i < count; ++i) {
      if (sequences[i] == sequence) return;  // duplicate: keep first seen
      if (sequenceLess(sequence, sequences[i])) {
        position = i;
        break;
      }
    }
    for (size_t i = count; i > position; --i) {
      sequences[i] = sequences[i - 1];
      samples[i] = samples[i - 1];
    }
    sequences[position] = sequence;
    samples[position] = sample;
    ++count;
  }

  void removeAt(size_t index) {
    for (size_t i = index; i + 1 < count_; ++i) {
      sequences_[i] = sequences_[i + 1];
      records_[i] = records_[i + 1];
    }
    if (count_ > 0u) --count_;
  }

  void removeSequence(uint32_t sequence) {
    for (size_t i = 0; i < count_; ++i) {
      if (sequences_[i] == sequence) {
        removeAt(i);
        return;
      }
    }
  }

  size_t chooseWriteSlot() const {
    for (size_t i = 0; i < Capacity; ++i) {
      if (slotStates_[i] == SlotState::Empty) return i;
    }
    for (size_t i = 0; i < Capacity; ++i) {
      if (slotStates_[i] == SlotState::Corrupt) return i;
    }
    if (count_ == 0u) return Capacity;
    const uint32_t oldest = sequences_[0];
    for (size_t i = 0; i < Capacity; ++i) {
      if (slotStates_[i] == SlotState::Valid && slotSequences_[i] == oldest) {
        return i;
      }
    }
    return Capacity;
  }

  void invalidateSlot(size_t index) {
    if (slotStates_[index] == SlotState::Valid) {
      removeSequence(slotSequences_[index]);
    }
    if (slotStates_[index] != SlotState::Corrupt) ++corruptSlots_;
    slotStates_[index] = SlotState::Corrupt;
    slotSequences_[index] = 0u;
  }

  bool budgetAllows(uint32_t nowMs) const {
    const WriteBudget& budget = config_.budget;
    if (!hasAppend_) return true;
    if (timeBefore(nowMs, lastAppendMs_)) return false;
    if (budget.minAppendIntervalMs != 0u &&
        (nowMs - lastAppendMs_) < budget.minAppendIntervalMs) {
      return false;
    }
    if (budget.maxAppendsPerWindow == 0u || budget.windowMs == 0u) return true;
    if (timeBefore(nowMs, windowStartMs_) ||
        (nowMs - windowStartMs_) >= budget.windowMs) {
      return true;
    }
    return appendsInWindow_ < budget.maxAppendsPerWindow;
  }

  void commitBudget(uint32_t nowMs) {
    const WriteBudget& budget = config_.budget;
    if (!hasAppend_) {
      hasAppend_ = true;
      windowStartMs_ = nowMs;
      appendsInWindow_ = 0u;
    } else if (budget.maxAppendsPerWindow != 0u && budget.windowMs != 0u &&
               (timeBefore(nowMs, windowStartMs_) ||
                (nowMs - windowStartMs_) >= budget.windowMs)) {
      windowStartMs_ = nowMs;
      appendsInWindow_ = 0u;
    }
    ++appendsInWindow_;
    lastAppendMs_ = nowMs;
  }

  static size_t appendText(char* destination, size_t capacity, size_t position,
                           const char* text) {
    for (; *text != '\0'; ++text) {
      if (position < capacity) destination[position] = *text;
      ++position;
    }
    return position;
  }

  static size_t appendChar(char* destination, size_t capacity, size_t position,
                           char value) {
    if (position < capacity) destination[position] = value;
    return position + 1u;
  }

  static size_t appendU64(char* destination, size_t capacity, size_t position,
                          uint64_t value) {
    char digits[20];
    size_t length = 0;
    do {
      digits[length++] = static_cast<char>('0' + (value % 10u));
      value /= 10u;
    } while (value != 0u);
    while (length > 0u) {
      position = appendChar(destination, capacity, position, digits[--length]);
    }
    return position;
  }

  static size_t appendI64(char* destination, size_t capacity, size_t position,
                          int64_t value) {
    if (value < 0) {
      position = appendChar(destination, capacity, position, '-');
      const uint64_t magnitude =
          static_cast<uint64_t>(-(value + 1)) + 1u;  // safe for INT64_MIN
      return appendU64(destination, capacity, position, magnitude);
    }
    return appendU64(destination, capacity, position,
                     static_cast<uint64_t>(value));
  }

  static size_t appendBool(char* destination, size_t capacity, size_t position,
                           bool value) {
    return appendChar(destination, capacity, position, value ? '1' : '0');
  }

  static size_t appendFloat(char* destination, size_t capacity,
                            size_t position, float value) {
    char safe[64];
    size_t safeLength = detail::formatFloat(value, safe, sizeof safe);
    for (size_t i = 0; i < safeLength; ++i) {
      position = appendChar(destination, capacity, position, safe[i]);
    }
    return position;
  }

  static constexpr const char* csvHeader() {
    return "sequence,id,deviceTimeMs,wallClockValid,wallClockEpochMs,"
           "estimatedX,estimatedY,moistureValid,moisturePct,npkValid,"
           "nitrogen,phosphorus,potassium,temperatureValid,temperatureC,"
           "irrigationMs\n";
  }

  static size_t formatCsvRow(char* destination, size_t capacity,
                             size_t position, uint32_t sequence,
                             const SampleRecord& sample) {
    position = appendU64(destination, capacity, position, sequence);
    position = appendChar(destination, capacity, position, ',');
    position = appendU64(destination, capacity, position, sample.id);
    position = appendChar(destination, capacity, position, ',');
    position = appendU64(destination, capacity, position, sample.deviceTimeMs);
    position = appendChar(destination, capacity, position, ',');
    position = appendBool(destination, capacity, position,
                          sample.wallClockValid);
    position = appendChar(destination, capacity, position, ',');
    position = appendI64(destination, capacity, position,
                         sample.wallClockEpochMs);
    position = appendChar(destination, capacity, position, ',');
    position = appendFloat(destination, capacity, position, sample.estimatedX);
    position = appendChar(destination, capacity, position, ',');
    position = appendFloat(destination, capacity, position, sample.estimatedY);
    position = appendChar(destination, capacity, position, ',');
    position = appendBool(destination, capacity, position, sample.moistureValid);
    position = appendChar(destination, capacity, position, ',');
    position = appendFloat(destination, capacity, position, sample.moisturePct);
    position = appendChar(destination, capacity, position, ',');
    position = appendBool(destination, capacity, position, sample.npkValid);
    position = appendChar(destination, capacity, position, ',');
    position = appendU64(destination, capacity, position, sample.nitrogen);
    position = appendChar(destination, capacity, position, ',');
    position = appendU64(destination, capacity, position, sample.phosphorus);
    position = appendChar(destination, capacity, position, ',');
    position = appendU64(destination, capacity, position, sample.potassium);
    position = appendChar(destination, capacity, position, ',');
    position = appendBool(destination, capacity, position,
                          sample.temperatureValid);
    position = appendChar(destination, capacity, position, ',');
    position = appendFloat(destination, capacity, position, sample.temperatureC);
    position = appendChar(destination, capacity, position, ',');
    position = appendU64(destination, capacity, position, sample.irrigationMs);
    position = appendChar(destination, capacity, position, '\n');
    return position;
  }
};

inline bool isValidSample(const SampleRecord& sample) noexcept {
  if (!std::isfinite(sample.estimatedX) ||
      !std::isfinite(sample.estimatedY)) {
    return false;
  }
  if (sample.moistureValid &&
      (!std::isfinite(sample.moisturePct) || sample.moisturePct < 0.0f ||
       sample.moisturePct > 100.0f)) {
    return false;
  }
  if (sample.temperatureValid && !std::isfinite(sample.temperatureC)) {
    return false;
  }
  return true;
}

inline SampleRecord normalizedSample(const SampleRecord& sample) noexcept {
  SampleRecord result = sample;
  if (!result.wallClockValid) result.wallClockEpochMs = 0;
  if (!result.moistureValid) result.moisturePct = 0.0f;
  if (!result.npkValid) {
    result.nitrogen = 0;
    result.phosphorus = 0;
    result.potassium = 0;
  }
  if (!result.temperatureValid) result.temperatureC = 0.0f;
  if (result.estimatedX == 0.0f) result.estimatedX = 0.0f;
  if (result.estimatedY == 0.0f) result.estimatedY = 0.0f;
  if (result.moisturePct == 0.0f) result.moisturePct = 0.0f;
  if (result.temperatureC == 0.0f) result.temperatureC = 0.0f;
  return result;
}

template <std::size_t Capacity>
StoreStatus SampleStore<Capacity>::load() {
  if (!capacityOk()) {
    lastBackend_ = StorageStatus::Full;
    records_.fill(SampleRecord{});
    sequences_.fill(0u);
    slotSequences_.fill(0u);
    slotStates_.fill(SlotState::Empty);
    count_ = 0u;
    corruptSlots_ = 0u;
    nextSequence_ = 1u;
    loaded_ = true;
    return StoreStatus::StorageFull;
  }

  std::array<SampleRecord, Capacity> decodedRecords{};
  std::array<uint32_t, Capacity> decodedSequences{};
  std::array<uint32_t, Capacity> decodedSlotSequences{};
  std::array<SlotState, Capacity> decodedStates{};
  size_t decodedCount = 0u;
  size_t corruptCount = 0u;

  for (size_t i = 0; i < Capacity; ++i) {
    std::array<uint8_t, format::kSlotSize> bytes{};
    const StorageStatus readStatus = backend_.read(
        slotOffset(i), bytes.data(), bytes.size());
    lastBackend_ = readStatus;
    if (readStatus != StorageStatus::Ok) return fromBackend(readStatus);

    SlotState state = SlotState::Corrupt;
    Decoded decoded;
    decodeSlot(bytes, state, decoded);
    decodedStates[i] = state;
    if (state == SlotState::Corrupt) {
      ++corruptCount;
    } else if (state == SlotState::Valid) {
      decodedSlotSequences[i] = decoded.sequence;
      insertSorted(decoded.sequence, decoded.sample, decodedRecords.data(),
                   decodedSequences.data(), decodedCount);
    }
  }

  records_ = decodedRecords;
  sequences_ = decodedSequences;
  slotSequences_ = decodedSlotSequences;
  slotStates_ = decodedStates;
  count_ = decodedCount;
  corruptSlots_ = corruptCount;
  nextSequence_ = count_ == 0u ? 1u : sequences_[count_ - 1u] + 1u;
  loaded_ = true;
  return StoreStatus::Ok;
}

template <std::size_t Capacity>
StoreStatus SampleStore<Capacity>::append(const SampleRecord& input,
                                          uint32_t nowMs) {
  if (!loaded_) return StoreStatus::NotLoaded;
  if (!capacityOk()) {
    lastBackend_ = StorageStatus::Full;
    return StoreStatus::StorageFull;
  }

  const SampleRecord sample = normalizedSample(input);
  if (!isValidSample(sample)) return StoreStatus::InvalidSample;
  if (!budgetAllows(nowMs)) return StoreStatus::RateLimited;

  const size_t slot = chooseWriteSlot();
  if (slot >= Capacity) return StoreStatus::StorageFull;

  const SlotState previous = slotStates_[slot];
  if (previous != SlotState::Empty) {
    const StorageStatus eraseStatus =
        backend_.erase(slotOffset(slot), format::kSlotSize);
    lastBackend_ = eraseStatus;
    if (eraseStatus != StorageStatus::Ok &&
        eraseStatus != StorageStatus::Unsupported) {
      return fromBackend(eraseStatus);
    }
  }

  const std::array<uint8_t, format::kSlotSize> bytes =
      encodeSlot(nextSequence_, sample);
  const StorageStatus writeStatus =
      backend_.write(slotOffset(slot), bytes.data(), bytes.size());
  lastBackend_ = writeStatus;
  if (writeStatus != StorageStatus::Ok) {
    invalidateSlot(slot);
    return fromBackend(writeStatus);
  }

  const StorageStatus syncStatus = backend_.sync();
  lastBackend_ = syncStatus;
  if (syncStatus != StorageStatus::Ok &&
      syncStatus != StorageStatus::Unsupported) {
    invalidateSlot(slot);
    return fromBackend(syncStatus);
  }

  const uint32_t writtenSequence = nextSequence_;
  if (previous == SlotState::Valid) {
    removeSequence(slotSequences_[slot]);
  } else if (previous == SlotState::Corrupt && corruptSlots_ > 0u) {
    --corruptSlots_;
  }
  slotStates_[slot] = SlotState::Valid;
  slotSequences_[slot] = writtenSequence;
  insertSorted(writtenSequence, sample, records_.data(), sequences_.data(),
               count_);
  ++nextSequence_;
  commitBudget(nowMs);
  return StoreStatus::Ok;
}

template <std::size_t Capacity>
StoreStatus SampleStore<Capacity>::clear() {
  if (!capacityOk()) {
    lastBackend_ = StorageStatus::Full;
    return StoreStatus::StorageFull;
  }
  for (size_t i = 0; i < Capacity; ++i) {
    const StorageStatus eraseStatus =
        backend_.erase(slotOffset(i), format::kSlotSize);
    lastBackend_ = eraseStatus;
    if (eraseStatus != StorageStatus::Ok &&
        eraseStatus != StorageStatus::Unsupported) {
      return fromBackend(eraseStatus);
    }
  }
  const StorageStatus syncStatus = backend_.sync();
  lastBackend_ = syncStatus;
  if (syncStatus != StorageStatus::Ok &&
      syncStatus != StorageStatus::Unsupported) {
    return fromBackend(syncStatus);
  }

  records_.fill(SampleRecord{});
  sequences_.fill(0u);
  slotSequences_.fill(0u);
  slotStates_.fill(SlotState::Empty);
  count_ = 0u;
  corruptSlots_ = 0u;
  nextSequence_ = 1u;
  loaded_ = true;
  return StoreStatus::Ok;
}

template <std::size_t Capacity>
bool SampleStore<Capacity>::get(size_t index, SampleRecord& out) const {
  if (index >= count_) return false;
  out = records_[index];
  return true;
}

template <std::size_t Capacity>
size_t SampleStore<Capacity>::copyAll(SampleRecord* out,
                                      size_t outCapacity) const {
  if (out == nullptr) return 0u;
  size_t copied = count_ < outCapacity ? count_ : outCapacity;
  for (size_t i = 0; i < copied; ++i) out[i] = records_[i];
  return copied;
}

template <std::size_t Capacity>
bool SampleStore<Capacity>::writeBudgetAllows(uint32_t nowMs) const {
  return budgetAllows(nowMs);
}

template <std::size_t Capacity>
void SampleStore<Capacity>::resetWriteBudget(uint32_t nowMs) {
  hasAppend_ = false;
  lastAppendMs_ = nowMs;
  windowStartMs_ = nowMs;
  appendsInWindow_ = 0u;
}

template <std::size_t Capacity>
size_t SampleStore<Capacity>::csvSize(bool includeHeader) const {
  size_t total = 0u;
  if (includeHeader) {
    total += appendText(nullptr, 0u, 0u, csvHeader());
  }
  for (size_t i = 0; i < count_; ++i) {
    total += formatCsvRow(nullptr, 0u, 0u, sequences_[i], records_[i]);
  }
  return total;
}

template <std::size_t Capacity>
size_t SampleStore<Capacity>::writeCsv(char* buffer, size_t bufferSize,
                                       bool includeHeader) const {
  if (buffer == nullptr || bufferSize == 0u) return 0u;
  const size_t needed = csvSize(includeHeader);
  if (bufferSize <= needed) {
    buffer[0] = '\0';
    return 0u;
  }

  size_t position = 0u;
  if (includeHeader) {
    position = appendText(buffer, bufferSize, position, csvHeader());
  }
  for (size_t i = 0; i < count_; ++i) {
    position = formatCsvRow(buffer, bufferSize, position, sequences_[i],
                            records_[i]);
  }
  buffer[position] = '\0';
  return position;
}

}  // namespace storage
}  // namespace agrirover
