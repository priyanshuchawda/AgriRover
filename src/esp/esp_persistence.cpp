#include "esp_persistence.h"

#include <FS.h>
#include <LittleFS.h>

#include <cstddef>
#include <cstdio>
#include <cstring>

using namespace agrirover;

namespace {

constexpr char kAuthPath[] = "/auth.bin";
constexpr uint8_t kMagic[4] = {'A', 'G', 'R', '1'};
constexpr uint8_t kCalibrationMagic[4] = {'A', 'G', 'C', '1'};
constexpr char kCalibrationPath[] = "/calibration.bin";

uint16_t crc16(const uint8_t* data, size_t length) {
  uint16_t crc = 0xFFFFu;
  for (size_t i = 0; i < length; ++i) {
    crc ^= static_cast<uint16_t>(data[i]);
    for (uint8_t bit = 0; bit < 8u; ++bit) {
      crc = (crc & 0x0001u) != 0u ? static_cast<uint16_t>((crc >> 1) ^ 0xA001u)
                                : static_cast<uint16_t>(crc >> 1);
    }
  }
  return crc;
}

struct AuthBlob {
  uint8_t magic[4];
  char setupKey[33];
  uint8_t hasWifi;
  char ssid[33];
  char password[64];
  uint16_t crc;
};

static_assert(sizeof(AuthBlob) == 138u, "unexpected auth blob layout");

struct CalibrationBlob {
  uint8_t magic[4];
  uint8_t staged;
  float moistureTargetPct;
  float moistureHysteresisPct;
  uint32_t irrigationNominalMs;
  uint32_t irrigationMaxMs;
  uint32_t irrigationCooldownMs;
  float obstacleStopCm;
  float lowBatteryV;
  uint32_t sensorTimeoutMs;
  uint16_t crc;
};

}  // namespace

bool EspPersistence::begin() {
  available_ = LittleFS.begin();
  return available_;
}

bool EspPersistence::readFile(const char* path, uint8_t* out, size_t capacity,
                              size_t& length) {
  length = 0;
  if (!LittleFS.exists(path) || out == nullptr || capacity == 0) {
    return false;
  }
  File file = LittleFS.open(path, "r");
  if (!file || file.size() > capacity) {
    return false;
  }
  length = file.read(out, capacity);
  return length == file.size();
}

bool EspPersistence::writeFileAtomic(const char* path, const uint8_t* data,
                                     size_t length) {
  if (path == nullptr || data == nullptr) {
    return false;
  }
  char temporary[64] = {};
  if (std::snprintf(temporary, sizeof(temporary), "%s.tmp", path) < 0 ||
      std::strlen(temporary) + 1u > sizeof(temporary)) {
    return false;
  }
  File temp = LittleFS.open(temporary, "w");
  if (!temp) {
    return false;
  }
  const size_t written = temp.write(data, length);
  temp.flush();
  temp.close();
  if (written != length) {
    LittleFS.remove(temporary);
    return false;
  }
  if (LittleFS.exists(path) && !LittleFS.remove(path)) {
    LittleFS.remove(temporary);
    return false;
  }
  if (!LittleFS.rename(temporary, path)) {
    LittleFS.remove(temporary);
    return false;
  }
  return true;
}

bool EspPersistence::removeFile(const char* path) {
  if (!LittleFS.exists(path)) {
    return true;
  }
  return LittleFS.remove(path);
}

bool EspPersistence::loadOrCreateAuth(DeviceAuth& auth) {
  AuthBlob blob{};
  size_t length = 0;
  const bool loaded = available_ && readFile(kAuthPath,
                                             reinterpret_cast<uint8_t*>(&blob),
                                             sizeof(blob), length);
  if (loaded && length == sizeof(blob) &&
      std::memcmp(blob.magic, kMagic, sizeof(kMagic)) == 0 &&
      blob.crc == crc16(reinterpret_cast<const uint8_t*>(&blob),
                        offsetof(AuthBlob, crc)) &&
      auth.setSetupKey(blob.setupKey)) {
    if (blob.hasWifi != 0u &&
        DeviceAuth::validWifiCredentials(blob.ssid, blob.password)) {
      auth.setWifiCredentials(blob.ssid, blob.password);
    }
    return true;
  }

  if (!auth.generateSetupKey(static_cast<uint32_t>(micros()),
                             static_cast<uint32_t>(ESP.getChipId()))) {
    return false;
  }
  return available_ ? saveAuth(auth) : true;
}

bool EspPersistence::saveAuth(const DeviceAuth& auth) {
  if (!available_ || auth.setupKey()[0] == '\0') {
    return false;
  }
  AuthBlob blob{};
  std::memcpy(blob.magic, kMagic, sizeof(kMagic));
  std::memcpy(blob.setupKey, auth.setupKey(), sizeof(blob.setupKey));
  blob.hasWifi = auth.hasWifiCredentials() ? 1u : 0u;
  if (blob.hasWifi != 0u) {
    std::memcpy(blob.ssid, auth.wifiSsid(), sizeof(blob.ssid));
    std::memcpy(blob.password, auth.wifiPassword(), sizeof(blob.password));
  }
  blob.crc = crc16(reinterpret_cast<const uint8_t*>(&blob),
                   offsetof(AuthBlob, crc));
  return writeFileAtomic(kAuthPath, reinterpret_cast<const uint8_t*>(&blob),
                         sizeof(blob));
}

bool EspPersistence::clearAuth() {
  return !available_ || removeFile(kAuthPath);
}

bool EspPersistence::loadCalibration(DeviceCalibration& calibration) {
  CalibrationBlob blob{};
  size_t length = 0;
  if (!available_ ||
      !readFile(kCalibrationPath, reinterpret_cast<uint8_t*>(&blob),
                sizeof(blob), length) ||
      length != sizeof(blob) ||
      std::memcmp(blob.magic, kCalibrationMagic, sizeof(kCalibrationMagic)) !=
          0 ||
      blob.crc != crc16(reinterpret_cast<const uint8_t*>(&blob),
                        offsetof(CalibrationBlob, crc))) {
    return false;
  }

  DeviceCalibration::Values values{};
  values.moistureTargetPct = blob.moistureTargetPct;
  values.moistureHysteresisPct = blob.moistureHysteresisPct;
  values.irrigationNominalMs = blob.irrigationNominalMs;
  values.irrigationMaxMs = blob.irrigationMaxMs;
  values.irrigationCooldownMs = blob.irrigationCooldownMs;
  values.obstacleStopCm = blob.obstacleStopCm;
  values.lowBatteryV = blob.lowBatteryV;
  values.sensorTimeoutMs = blob.sensorTimeoutMs;
  return calibration.stage(values);
}

bool EspPersistence::saveCalibration(const DeviceCalibration& calibration) {
  if (!available_ || !calibration.staged()) {
    return false;
  }
  CalibrationBlob blob{};
  std::memcpy(blob.magic, kCalibrationMagic, sizeof(kCalibrationMagic));
  blob.staged = 1u;
  const DeviceCalibration::Values& values = calibration.values();
  blob.moistureTargetPct = values.moistureTargetPct;
  blob.moistureHysteresisPct = values.moistureHysteresisPct;
  blob.irrigationNominalMs = values.irrigationNominalMs;
  blob.irrigationMaxMs = values.irrigationMaxMs;
  blob.irrigationCooldownMs = values.irrigationCooldownMs;
  blob.obstacleStopCm = values.obstacleStopCm;
  blob.lowBatteryV = values.lowBatteryV;
  blob.sensorTimeoutMs = values.sensorTimeoutMs;
  blob.crc = crc16(reinterpret_cast<const uint8_t*>(&blob),
                   offsetof(CalibrationBlob, crc));
  return writeFileAtomic(kCalibrationPath,
                         reinterpret_cast<const uint8_t*>(&blob),
                         sizeof(blob));
}
