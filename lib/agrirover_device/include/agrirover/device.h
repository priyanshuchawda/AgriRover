#pragma once

#include <cstddef>
#include <cstdint>

#include "agrirover/api.h"
#include "agrirover/rover.h"

namespace agrirover {

// The dashboard must never confuse a host simulation with a live board.
enum class DeviceTransport : uint8_t {
  Simulation = 0,
  DeviceUncommissioned,
  DeviceCommissioned
};

const char* deviceTransportName(DeviceTransport transport);

// The HTTP transport reads history through this narrow boundary so the
// storage implementation remains portable and testable off-hardware.
class IHistorySource {
 public:
  virtual ~IHistorySource() = default;
  virtual uint32_t count() const = 0;
  virtual size_t recentJson(char* out, size_t capacity) = 0;
  virtual size_t csv(char* out, size_t capacity) = 0;
};

// Escaped form bodies are accepted for provisioning/time endpoints only.
// Control command bodies remain strict and are validated by ApiGateway.
bool validFormBody(const char* body, size_t length);
bool urlDecode(const char* source, size_t length, char* out, size_t capacity,
               size_t& outLength);

// Finds a key without allocating. Separators are '&' and '\n'.
bool hasFormKey(const char* body, size_t length, const char* key);
bool formValue(const char* body, size_t length, const char* key, char* out,
               size_t capacity, bool decode);

// Copies a bounded command body, injects a monotonic nonzero id when absent,
// and appends the CSRF token from the HttpOnly session cookie. The token is
// never returned to JavaScript in JSON.
bool prepareCommandBody(const char* source, size_t length, char* out,
                        size_t capacity, uint32_t commandId,
                        const char* csrfToken);

// Parses `agrirover_session=<32 hex>` from a Cookie header.
bool cookieToken(const char* cookieHeader, char token[33]);

// Calibration values are staged only. They are never applied to the active
// Rover configuration until hardware commissioning is explicitly approved.
class DeviceCalibration {
 public:
  struct Values {
    float moistureTargetPct = 0.0f;
    float moistureHysteresisPct = 0.0f;
    uint32_t irrigationNominalMs = 0;
    uint32_t irrigationMaxMs = 0;
    uint32_t irrigationCooldownMs = 0;
    float obstacleStopCm = 0.0f;
    float lowBatteryV = 0.0f;
    uint32_t sensorTimeoutMs = 0;
  };

  bool stage(const Values& values);
  void clear();
  bool staged() const { return staged_; }
  const Values& values() const { return values_; }

 private:
  Values values_{};
  bool staged_ = false;
};

// All device secrets are runtime-generated or supplied at commissioning.
// No credential has a compiled-in default.
class DeviceAuth {
 public:
  static constexpr size_t kKeyLength = 32;
  static constexpr size_t kSsidCapacity = 33;
  static constexpr size_t kPasswordCapacity = 64;

  DeviceAuth() = default;

  bool generateSetupKey(uint32_t entropyA, uint32_t entropyB);
  bool setSetupKey(const char* key);
  bool verifySetupKey(const char* key) const;
  const char* setupKey() const { return setupKey_; }

  static bool validWifiCredentials(const char* ssid, const char* password);
  bool setWifiCredentials(const char* ssid, const char* password);
  void clearWifiCredentials();
  bool hasWifiCredentials() const { return hasWifi_; }

  const char* wifiSsid() const { return wifiSsid_; }
  const char* wifiPassword() const { return wifiPassword_; }

  bool setWallClock(int64_t epochMs);
  bool wallClockValid() const { return wallClockValid_; }
  int64_t wallClockEpochMs() const { return wallClockEpochMs_; }

  bool commissioned() const { return commissioned_; }

 private:
  static bool isHex32(const char* value);
  static bool constantTimeEquals(const char* a, const char* b, size_t length);
  static bool writeBounded(char* destination, size_t capacity, const char* value);

  char setupKey_[kKeyLength + 1] = {};
  char wifiSsid_[kSsidCapacity] = {};
  char wifiPassword_[kPasswordCapacity] = {};
  bool hasWifi_ = false;
  bool wallClockValid_ = false;
  int64_t wallClockEpochMs_ = 0;
  bool commissioned_ = false;
};

// Adds transport/clock/commissioning fields to a telemetry JSON object.
// `telemetryJson` must be a complete object produced by telemetryJson().
size_t augmentTelemetryJson(const char* telemetryJson, DeviceTransport transport,
                            uint32_t deviceTimeMs, const DeviceAuth& auth,
                            char* out, size_t capacity);

}  // namespace agrirover
