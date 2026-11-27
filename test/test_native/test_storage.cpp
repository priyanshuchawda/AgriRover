#include <unity.h>

#include <agrirover/storage.h>

#include <array>
#include <cstring>

namespace {

using namespace agrirover::storage;

// Deterministic in-memory flash-like backend. No filesystem, no allocation.
template <std::size_t Slots>
class FakeStorageBackendT final : public IStorageBackend {
 public:
  static constexpr std::size_t kBytes = Slots * format::kSlotSize;

  FakeStorageBackendT() { bytes.fill(0xFFu); }

  std::size_t capacityBytes() const override { return bytes.size(); }

  StorageStatus read(uint32_t offset, uint8_t* destination,
                     std::size_t length) override {
    if (destination == nullptr || !inBounds(offset, length)) {
      return StorageStatus::InvalidArgument;
    }
    std::memcpy(destination, bytes.data() + offset, length);
    return StorageStatus::Ok;
  }

  StorageStatus write(uint32_t offset, const uint8_t* source,
                      std::size_t length) override {
    if (source == nullptr || !inBounds(offset, length)) {
      return StorageStatus::InvalidArgument;
    }
    if (partialWriteBytes != 0u && length > partialWriteBytes) {
      // Simulate power loss mid-slot: prefix lands, remainder stays erased
      // (or whatever was there before), and the driver reports failure.
      std::memcpy(bytes.data() + offset, source, partialWriteBytes);
      partialWriteBytes = 0u;
      return StorageStatus::WriteFailed;
    }
    std::memcpy(bytes.data() + offset, source, length);
    ++writeCount;
    return StorageStatus::Ok;
  }

  StorageStatus erase(uint32_t offset, std::size_t length) override {
    if (!inBounds(offset, length)) return StorageStatus::InvalidArgument;
    std::memset(bytes.data() + offset, 0xFF, length);
    ++eraseCount;
    return StorageStatus::Ok;
  }

  StorageStatus sync() override {
    ++syncCount;
    return StorageStatus::Ok;
  }

  std::array<uint8_t, kBytes> bytes{};
  std::size_t partialWriteBytes = 0u;
  std::size_t writeCount = 0u;
  std::size_t eraseCount = 0u;
  std::size_t syncCount = 0u;

 private:
  bool inBounds(uint32_t offset, std::size_t length) const {
    const std::size_t start = static_cast<std::size_t>(offset);
    return start <= bytes.size() && length <= bytes.size() - start;
  }
};

using FakeStorageBackend = FakeStorageBackendT<8>;

void assertStatus(StoreStatus expected, StoreStatus actual) {
  TEST_ASSERT_EQUAL_INT(static_cast<int>(expected), static_cast<int>(actual));
}

SampleRecord makeSample(uint32_t id, uint32_t deviceTimeMs,
                        int64_t wallClockEpochMs) {
  SampleRecord sample;
  sample.id = id;
  sample.deviceTimeMs = deviceTimeMs;
  sample.wallClockValid = true;
  sample.wallClockEpochMs = wallClockEpochMs;
  sample.estimatedX = static_cast<float>(id) * 1.25f;
  sample.estimatedY = -static_cast<float>(id) * 0.5f;
  sample.moistureValid = true;
  sample.moisturePct = 20.0f + static_cast<float>(id % 10u);
  sample.npkValid = true;
  sample.nitrogen = static_cast<uint16_t>(40u + id);
  sample.phosphorus = static_cast<uint16_t>(20u + id);
  sample.potassium = static_cast<uint16_t>(60u + id);
  sample.temperatureValid = true;
  sample.temperatureC = 24.5f + static_cast<float>(id % 5u);
  sample.irrigationMs = 100u * id;
  return sample;
}

void corruptSlotCrc(FakeStorageBackend& backend, std::size_t slot) {
  const std::size_t offset =
      slot * format::kSlotSize + format::kPayloadSize;
  backend.bytes[offset] ^= 0xA5u;
}

std::size_t countChar(const char* text, char needle) {
  std::size_t count = 0u;
  for (; *text != '\0'; ++text) {
    if (*text == needle) ++count;
  }
  return count;
}

std::size_t commasOnLine(const char* line) {
  std::size_t count = 0u;
  for (; *line != '\0' && *line != '\n'; ++line) {
    if (*line == ',') ++count;
  }
  return count;
}

bool contains(const char* haystack, const char* needle) {
  return std::strstr(haystack, needle) != nullptr;
}

}  // namespace

void test_storage_csv_has_bounded_complete_records(void) {
  FakeStorageBackend backend;
  SampleStore<4> store(backend);
  assertStatus(StoreStatus::Ok, store.begin());

  SampleRecord first = makeSample(7u, 12345u, 1700000000123LL);
  first.estimatedX = -0.0f;
  first.estimatedY = 123456.75f;
  first.moisturePct = 42.25f;
  first.temperatureC = -3.5f;
  assertStatus(StoreStatus::Ok, store.append(first, 0u));

  SampleRecord second = makeSample(8u, 54321u, 999999999999LL);
  second.wallClockValid = false;
  second.moistureValid = false;
  second.moisturePct = 77.0f;  // must be zeroed, not emitted
  second.npkValid = false;
  second.nitrogen = 65535u;
  second.phosphorus = 65535u;
  second.potassium = 65535u;
  second.temperatureValid = false;
  second.temperatureC = 88.0f;  // must be zeroed, not emitted
  assertStatus(StoreStatus::Ok, store.append(second, 0u));

  char tiny[16];
  tiny[0] = 'X';
  TEST_ASSERT_EQUAL_UINT(0u, store.writeCsv(tiny, sizeof tiny));
  TEST_ASSERT_EQUAL_CHAR('\0', tiny[0]);

  const std::size_t needed = store.csvSize();
  std::array<char, 1024> buffer{};
  TEST_ASSERT_TRUE(needed < buffer.size());
  TEST_ASSERT_EQUAL_UINT(static_cast<unsigned int>(needed),
                         store.writeCsv(buffer.data(), buffer.size()));
  TEST_ASSERT_EQUAL_CHAR('\0', buffer[needed]);

  const char* csv = buffer.data();
  TEST_ASSERT_TRUE(contains(csv, "sequence,id,deviceTimeMs,wallClockValid,"
                                 "wallClockEpochMs"));
  TEST_ASSERT_TRUE(contains(csv, "estimatedX,estimatedY,moistureValid,"
                                 "moisturePct,npkValid"));
  TEST_ASSERT_TRUE(contains(csv, "nitrogen,phosphorus,potassium,"
                                 "temperatureValid,temperatureC,irrigationMs"));

  // One header line and exactly one complete line per stored record.
  TEST_ASSERT_EQUAL_UINT(3u, countChar(csv, '\n'));
  std::size_t expectedColumns = 0u;
  bool firstLine = true;
  for (const char* line = csv; *line != '\0';) {
    const char* newline = std::strchr(line, '\n');
    TEST_ASSERT_NOT_NULL(newline);
    const std::size_t columns = commasOnLine(line);
    if (firstLine) {
      expectedColumns = columns;
      firstLine = false;
    } else {
      TEST_ASSERT_EQUAL_UINT(static_cast<unsigned int>(expectedColumns),
                             static_cast<unsigned int>(columns));
    }
    line = newline + 1;
  }

  // Numeric-only fields: no locale or injection characters can alter CSV.
  TEST_ASSERT_NULL(std::strchr(csv, '\r'));
  TEST_ASSERT_FALSE(contains(csv, "nan"));
  TEST_ASSERT_FALSE(contains(csv, "inf"));
  TEST_ASSERT_FALSE(contains(csv, "77.000"));
  TEST_ASSERT_FALSE(contains(csv, "88.000"));
  TEST_ASSERT_FALSE(contains(csv, "65535"));

  // deviceTimeMs and wallClockEpochMs are distinct columns and values.
  TEST_ASSERT_TRUE(contains(csv, "1,7,12345,1,1700000000123"));
  TEST_ASSERT_TRUE(contains(csv, "2,8,54321,0,0"));
  TEST_ASSERT_TRUE(contains(csv, "0.000,123456.750"));
}

void test_storage_recovers_corrupt_and_partial_records(void) {
  FakeStorageBackend backend;
  SampleStore<4> store(backend);
  assertStatus(StoreStatus::Ok, store.begin());

  for (uint32_t id = 1u; id <= 4u; ++id) {
    assertStatus(StoreStatus::Ok,
                 store.append(makeSample(id, id * 100u, 1000LL + id), 0u));
  }
  TEST_ASSERT_EQUAL_UINT(4u, store.count());
  TEST_ASSERT_TRUE(store.full());

  // Damage the CRC of the second-oldest slot. The other three are untouched.
  corruptSlotCrc(backend, 1u);
  assertStatus(StoreStatus::Ok, store.load());
  TEST_ASSERT_EQUAL_UINT(3u, store.count());
  TEST_ASSERT_EQUAL_UINT(1u, store.corruptSlotsSkipped());

  SampleRecord record;
  TEST_ASSERT_TRUE(store.get(0u, record));
  TEST_ASSERT_EQUAL_UINT(1u, record.id);
  TEST_ASSERT_TRUE(store.get(1u, record));
  TEST_ASSERT_EQUAL_UINT(3u, record.id);
  TEST_ASSERT_TRUE(store.get(2u, record));
  TEST_ASSERT_EQUAL_UINT(4u, record.id);
  TEST_ASSERT_FALSE(store.get(3u, record));

  // The next append recovers the corrupt slot without losing valid history.
  assertStatus(StoreStatus::Ok, store.append(makeSample(5u, 500u, 1005LL), 0u));
  TEST_ASSERT_EQUAL_UINT(4u, store.count());
  TEST_ASSERT_EQUAL_UINT(0u, store.corruptSlotsSkipped());
  TEST_ASSERT_TRUE(store.get(3u, record));
  TEST_ASSERT_EQUAL_UINT(5u, record.id);

  // Interrupted write: only a prefix lands and the driver reports failure.
  backend.partialWriteBytes = 5u;
  assertStatus(StoreStatus::BackendError,
               store.append(makeSample(6u, 600u, 1006LL), 0u));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(StorageStatus::WriteFailed),
                        static_cast<int>(store.lastBackendStatus()));
  TEST_ASSERT_EQUAL_UINT(3u, store.count());
  TEST_ASSERT_EQUAL_UINT(1u, store.corruptSlotsSkipped());

  assertStatus(StoreStatus::Ok, store.load());
  TEST_ASSERT_EQUAL_UINT(3u, store.count());
  TEST_ASSERT_EQUAL_UINT(1u, store.corruptSlotsSkipped());
  TEST_ASSERT_TRUE(store.get(0u, record));
  TEST_ASSERT_EQUAL_UINT(3u, record.id);
  TEST_ASSERT_TRUE(store.get(1u, record));
  TEST_ASSERT_EQUAL_UINT(4u, record.id);
  TEST_ASSERT_TRUE(store.get(2u, record));
  TEST_ASSERT_EQUAL_UINT(5u, record.id);

  // The following append reuses the torn slot; ids 3, 4 and 5 survive.
  assertStatus(StoreStatus::Ok, store.append(makeSample(6u, 600u, 1006LL), 0u));
  TEST_ASSERT_EQUAL_UINT(4u, store.count());
  TEST_ASSERT_EQUAL_UINT(0u, store.corruptSlotsSkipped());
  TEST_ASSERT_TRUE(store.get(0u, record));
  TEST_ASSERT_EQUAL_UINT(3u, record.id);
  TEST_ASSERT_TRUE(store.get(3u, record));
  TEST_ASSERT_EQUAL_UINT(6u, record.id);
}

void test_storage_rotation_and_write_budget(void) {
  FakeStorageBackend backend;
  SampleStore<4> store(backend);
  assertStatus(StoreStatus::Ok, store.begin());

  for (uint32_t id = 1u; id <= 6u; ++id) {
    assertStatus(StoreStatus::Ok,
                 store.append(makeSample(id, id * 10u, 2000LL + id), 0u));
    TEST_ASSERT_EQUAL_UINT(id < 4u ? id : 4u, store.count());
  }
  TEST_ASSERT_TRUE(store.full());
  TEST_ASSERT_EQUAL_UINT(6u, backend.writeCount);
  TEST_ASSERT_EQUAL_UINT(2u, backend.eraseCount);  // two rotations
  TEST_ASSERT_EQUAL_UINT(7u, store.nextSequence());

  SampleRecord record;
  TEST_ASSERT_TRUE(store.get(0u, record));
  TEST_ASSERT_EQUAL_UINT(3u, record.id);
  TEST_ASSERT_TRUE(store.get(1u, record));
  TEST_ASSERT_EQUAL_UINT(4u, record.id);
  TEST_ASSERT_TRUE(store.get(2u, record));
  TEST_ASSERT_EQUAL_UINT(5u, record.id);
  TEST_ASSERT_TRUE(store.get(3u, record));
  TEST_ASSERT_EQUAL_UINT(6u, record.id);

  SampleRecord copied[2] = {};
  TEST_ASSERT_EQUAL_UINT(2u, store.copyAll(copied, 2u));
  TEST_ASSERT_EQUAL_UINT(3u, copied[0].id);
  TEST_ASSERT_EQUAL_UINT(4u, copied[1].id);

  // A backend that is too small fails explicitly instead of overflowing.
  FakeStorageBackendT<2> smallBackend;
  SampleStore<4> smallStore(smallBackend);
  assertStatus(StoreStatus::StorageFull, smallStore.begin());
  TEST_ASSERT_EQUAL_UINT(0u, smallStore.count());
  assertStatus(StoreStatus::StorageFull,
               smallStore.append(makeSample(1u, 1u, 1LL), 0u));

  // Caller-supplied budget: interval and rolling window are both enforced.
  SampleStoreConfig config;
  config.budget.minAppendIntervalMs = 100u;
  config.budget.maxAppendsPerWindow = 2u;
  config.budget.windowMs = 250u;
  FakeStorageBackend budgetBackend;
  SampleStore<4> budgetStore(budgetBackend, config);
  assertStatus(StoreStatus::Ok, budgetStore.begin());

  assertStatus(StoreStatus::Ok,
               budgetStore.append(makeSample(101u, 1001u, 3001LL), 0u));
  TEST_ASSERT_FALSE(budgetStore.writeBudgetAllows(50u));
  assertStatus(StoreStatus::RateLimited,
               budgetStore.append(makeSample(102u, 1002u, 3002LL), 50u));
  assertStatus(StoreStatus::Ok,
               budgetStore.append(makeSample(102u, 1002u, 3002LL), 100u));
  TEST_ASSERT_FALSE(budgetStore.writeBudgetAllows(200u));
  assertStatus(StoreStatus::RateLimited,
               budgetStore.append(makeSample(103u, 1003u, 3003LL), 200u));
  assertStatus(StoreStatus::Ok,
               budgetStore.append(makeSample(103u, 1003u, 3003LL), 350u));
  assertStatus(StoreStatus::RateLimited,
               budgetStore.append(makeSample(104u, 1004u, 3004LL), 400u));
  assertStatus(StoreStatus::Ok,
               budgetStore.append(makeSample(104u, 1004u, 3004LL), 450u));

  TEST_ASSERT_EQUAL_UINT(4u, budgetStore.count());
  TEST_ASSERT_EQUAL_UINT(4u, budgetBackend.writeCount);
  TEST_ASSERT_TRUE(budgetStore.get(0u, record));
  TEST_ASSERT_EQUAL_UINT(101u, record.id);
  TEST_ASSERT_TRUE(budgetStore.get(3u, record));
  TEST_ASSERT_EQUAL_UINT(104u, record.id);

  assertStatus(StoreStatus::Ok, store.clear());
  TEST_ASSERT_TRUE(store.empty());
  TEST_ASSERT_EQUAL_UINT(0u, store.count());
  TEST_ASSERT_EQUAL_UINT(1u, store.nextSequence());
  bool allErased = true;
  for (uint8_t byte : backend.bytes) {
    if (byte != 0xFFu) allErased = false;
  }
  TEST_ASSERT_TRUE(allErased);
}
