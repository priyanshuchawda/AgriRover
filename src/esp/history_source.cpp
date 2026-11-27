#include "history_source.h"

#include <cstdio>
#include <cstring>

namespace {
constexpr size_t kRecentLimit = 50u;
}

EspHistorySource::EspHistorySource(agrirover::DeviceAuth& auth)
    : auth_(auth),
      config_{{1000u, 3u, 60000u}},
      store_(backend_, config_) {}

bool EspHistorySource::begin() {
  if (!backend_.begin()) {
    return false;
  }
  return store_.begin() == agrirover::storage::StoreStatus::Ok;
}

void EspHistorySource::observe(const agrirover::Telemetry& telemetry,
                               uint32_t nowMs) {
  if (telemetry.samplesCollected == lastSampleCount_) {
    return;
  }

  agrirover::storage::SampleRecord sample{};
  sample.id = telemetry.samplesCollected;
  sample.deviceTimeMs = nowMs;
  sample.wallClockValid = auth_.wallClockValid();
  sample.wallClockEpochMs =
      sample.wallClockValid ? auth_.wallClockEpochMs() : 0;
  sample.estimatedX = 0.0f;  // no encoder or verified speed calibration
  sample.estimatedY = 0.0f;
  sample.moistureValid = telemetry.sensors.moisture.valid;
  sample.moisturePct = telemetry.sensors.moisture.value;
  sample.npkValid = telemetry.sensors.npk.valid;
  sample.nitrogen = telemetry.sensors.npk.nitrogen;
  sample.phosphorus = telemetry.sensors.npk.phosphorus;
  sample.potassium = telemetry.sensors.npk.potassium;
  sample.temperatureValid = telemetry.sensors.temperature.valid;
  sample.temperatureC = telemetry.sensors.temperature.value;
  sample.irrigationMs = telemetry.pumpRuntimeMs >= lastPumpRuntimeMs_
                            ? telemetry.pumpRuntimeMs - lastPumpRuntimeMs_
                            : 0u;
  store_.append(sample, nowMs);

  lastSampleCount_ = telemetry.samplesCollected;
  lastPumpRuntimeMs_ = telemetry.pumpRuntimeMs;
}

uint32_t EspHistorySource::count() const {
  return static_cast<uint32_t>(store_.count());
}

size_t EspHistorySource::recentJson(char* out, size_t capacity) {
  if (out == nullptr || capacity < 3u) {
    return 0;
  }
  const size_t total = store_.count();
  const size_t start = total > kRecentLimit ? total - kRecentLimit : 0u;
  size_t cursor = 0;
  out[cursor++] = '[';
  bool first = true;
  for (size_t i = start; i < total; ++i) {
    agrirover::storage::SampleRecord record{};
    if (!store_.get(i, record)) {
      continue;
    }
    char moisture[24] = "null";
    char temperature[24] = "null";
    if (record.moistureValid) {
      std::snprintf(moisture, sizeof(moisture), "%.3f",
                    static_cast<double>(record.moisturePct));
    }
    if (record.temperatureValid) {
      std::snprintf(temperature, sizeof(temperature), "%.3f",
                    static_cast<double>(record.temperatureC));
    }
    const int written = std::snprintf(
        out + cursor, capacity - cursor,
        "%s{\"timeMs\":%lu,\"deviceTimeMs\":%lu,\"state\":\"SampleComplete\","
        "\"moisture\":%s,\"samples\":%lu,\"pump\":%s,\"fault\":\"none\","
        "\"moistureValid\":%s,\"npkValid\":%s,\"n\":%u,\"p\":%u,\"k\":%u,"
        "\"temperature\":%s,\"irrigationMs\":%lu,\"wallClockValid\":%s,"
        "\"wallClockEpochMs\":%lld}",
        first ? "" : ",", static_cast<unsigned long>(record.deviceTimeMs),
        static_cast<unsigned long>(record.deviceTimeMs), moisture,
        static_cast<unsigned long>(record.id),
        record.irrigationMs > 0u ? "true" : "false",
        record.moistureValid ? "true" : "false",
        record.npkValid ? "true" : "false",
        static_cast<unsigned>(record.nitrogen),
        static_cast<unsigned>(record.phosphorus),
        static_cast<unsigned>(record.potassium), temperature,
        static_cast<unsigned long>(record.irrigationMs),
        record.wallClockValid ? "true" : "false",
        static_cast<long long>(record.wallClockEpochMs));
    if (written <= 0 || static_cast<size_t>(written) >= capacity - cursor) {
      out[0] = '[';
      out[1] = ']';
      out[2] = '\0';
      return 2;
    }
    cursor += static_cast<size_t>(written);
    first = false;
  }
  out[cursor++] = ']';
  out[cursor] = '\0';
  return cursor;
}

size_t EspHistorySource::csv(char* out, size_t capacity) {
  return store_.writeCsv(out, capacity);
}
