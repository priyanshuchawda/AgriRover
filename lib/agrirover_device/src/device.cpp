#include "agrirover/device.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace agrirover {
namespace {

constexpr char kCookieName[] = "agrirover_session=";
constexpr size_t kCookieNameLength = sizeof(kCookieName) - 1u;
constexpr size_t kMaxFormLength = 1024u;

bool hexValue(char c, uint8_t& value) {
  if (c >= '0' && c <= '9') {
    value = static_cast<uint8_t>(c - '0');
    return true;
  }
  if (c >= 'a' && c <= 'f') {
    value = static_cast<uint8_t>(c - 'a' + 10);
    return true;
  }
  if (c >= 'A' && c <= 'F') {
    value = static_cast<uint8_t>(c - 'A' + 10);
    return true;
  }
  return false;
}

bool formAllowed(char c) {
  if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
      (c >= '0' && c <= '9')) {
    return true;
  }
  return c == '=' || c == '&' || c == '.' || c == '_' || c == '-' ||
         c == '%' || c == '\n';
}

size_t fieldEnd(const char* body, size_t length, size_t start) {
  size_t end = start;
  while (end < length && body[end] != '&' && body[end] != '\n') {
    ++end;
  }
  return end;
}

}  // namespace

const char* deviceTransportName(DeviceTransport transport) {
  switch (transport) {
    case DeviceTransport::Simulation:
      return "simulation";
    case DeviceTransport::DeviceUncommissioned:
      return "device_uncommissioned";
    case DeviceTransport::DeviceCommissioned:
      return "device_commissioned";
    default:
      return "unknown";
  }
}

bool validFormBody(const char* body, size_t length) {
  if (body == nullptr || length > kMaxFormLength) {
    return false;
  }
  for (size_t i = 0; i < length; ++i) {
    if (!formAllowed(body[i])) {
      return false;
    }
  }
  return true;
}

bool urlDecode(const char* source, size_t length, char* out, size_t capacity,
               size_t& outLength) {
  outLength = 0;
  if (source == nullptr || out == nullptr || capacity == 0) {
    return false;
  }
  for (size_t i = 0; i < length; ++i) {
    if (outLength + 1u >= capacity) {
      out[0] = '\0';
      outLength = 0;
      return false;
    }
    if (source[i] == '%') {
      if (i + 2u >= length) {
        out[0] = '\0';
        outLength = 0;
        return false;
      }
      uint8_t high = 0;
      uint8_t low = 0;
      if (!hexValue(source[i + 1u], high) || !hexValue(source[i + 2u], low)) {
        out[0] = '\0';
        outLength = 0;
        return false;
      }
      out[outLength++] = static_cast<char>((high << 4) | low);
      i += 2u;
    } else if (source[i] == '+') {
      out[outLength++] = ' ';
    } else {
      out[outLength++] = source[i];
    }
  }
  out[outLength] = '\0';
  return true;
}

bool hasFormKey(const char* body, size_t length, const char* key) {
  if (body == nullptr || key == nullptr) {
    return false;
  }
  const size_t keyLength = std::strlen(key);
  size_t start = 0;
  while (start < length) {
    const size_t end = fieldEnd(body, length, start);
    for (size_t i = start; i < end; ++i) {
      if (body[i] == '=') {
        if (i - start == keyLength &&
            std::memcmp(body + start, key, keyLength) == 0) {
          return true;
        }
        break;
      }
    }
    start = end < length ? end + 1u : end;
  }
  return false;
}

bool formValue(const char* body, size_t length, const char* key, char* out,
               size_t capacity, bool decode) {
  if (body == nullptr || key == nullptr || out == nullptr || capacity == 0) {
    return false;
  }
  const size_t keyLength = std::strlen(key);
  size_t start = 0;
  while (start < length) {
    const size_t end = fieldEnd(body, length, start);
    size_t equals = start;
    while (equals < end && body[equals] != '=') {
      ++equals;
    }
    if (equals < end && equals - start == keyLength &&
        std::memcmp(body + start, key, keyLength) == 0) {
      const char* value = body + equals + 1u;
      const size_t valueLength = end - equals - 1u;
      if (decode) {
        size_t decodedLength = 0;
        return urlDecode(value, valueLength, out, capacity, decodedLength);
      }
      if (valueLength + 1u > capacity) {
        out[0] = '\0';
        return false;
      }
      std::memcpy(out, value, valueLength);
      out[valueLength] = '\0';
      return true;
    }
    start = end < length ? end + 1u : end;
  }
  out[0] = '\0';
  return false;
}

bool prepareCommandBody(const char* source, size_t length, char* out,
                        size_t capacity, uint32_t commandId,
                        const char* csrfToken) {
  if (source == nullptr || out == nullptr || csrfToken == nullptr ||
      length > ApiGateway::kMaxBodyLength || capacity < length + 45u) {
    return false;
  }
  if (!validFormBody(source, length)) {
    return false;
  }

  size_t cursor = 0;
  if (!hasFormKey(source, length, "id")) {
    if (commandId == 0 || capacity - cursor < 16u) {
      return false;
    }
    const int written = std::snprintf(out + cursor, capacity - cursor,
                                      "id=%lu&", static_cast<unsigned long>(commandId));
    if (written <= 0 || static_cast<size_t>(written) >= capacity - cursor) {
      return false;
    }
    cursor += static_cast<size_t>(written);
  }

  if (length > capacity - cursor - 1u) {
    return false;
  }
  std::memcpy(out + cursor, source, length);
  cursor += length;

  const size_t tokenLength = std::strlen(csrfToken);
  if (tokenLength == 0 || tokenLength >= 33u ||
      capacity - cursor < tokenLength + 7u) {
    return false;
  }
  out[cursor++] = '&';
  std::memcpy(out + cursor, "csrf=", 5u);
  cursor += 5u;
  std::memcpy(out + cursor, csrfToken, tokenLength);
  cursor += tokenLength;
  out[cursor] = '\0';
  return true;
}

bool cookieToken(const char* cookieHeader, char token[33]) {
  if (cookieHeader == nullptr || token == nullptr) {
    return false;
  }
  token[0] = '\0';
  const char* cursor = cookieHeader;
  while (*cursor != '\0') {
    while (*cursor == ' ' || *cursor == '\t') {
      ++cursor;
    }
    if (std::strncmp(cursor, kCookieName, kCookieNameLength) != 0) {
      while (*cursor != '\0' && *cursor != ';') {
        ++cursor;
      }
      if (*cursor == ';') {
        ++cursor;
      }
      continue;
    }
    cursor += kCookieNameLength;
    size_t length = 0;
    while (length < 32u) {
      uint8_t digit = 0;
      if (!hexValue(cursor[length], digit)) {
        break;
      }
      ++length;
    }
    if (length != DeviceAuth::kKeyLength ||
        (cursor[length] != '\0' && cursor[length] != ';')) {
      return false;
    }
    std::memcpy(token, cursor, length);
    token[length] = '\0';
    return true;
  }
  return false;
}

bool DeviceCalibration::stage(const Values& values) {
  const bool finite = std::isfinite(values.moistureTargetPct) &&
                      std::isfinite(values.moistureHysteresisPct) &&
                      std::isfinite(values.obstacleStopCm) &&
                      std::isfinite(values.lowBatteryV) &&
                      values.moistureTargetPct > 0.0f &&
                      values.moistureTargetPct < 100.0f &&
                      values.moistureHysteresisPct > 0.0f &&
                      values.obstacleStopCm > 0.0f &&
                      values.lowBatteryV > 0.0f;
  if (!finite || values.irrigationNominalMs == 0u ||
      values.irrigationMaxMs < values.irrigationNominalMs ||
      values.irrigationCooldownMs == 0u || values.sensorTimeoutMs == 0u) {
    return false;
  }
  values_ = values;
  staged_ = true;
  return true;
}

void DeviceCalibration::clear() {
  values_ = Values{};
  staged_ = false;
}

bool DeviceAuth::isHex32(const char* value) {
  if (value == nullptr || std::strlen(value) != kKeyLength) {
    return false;
  }
  for (size_t i = 0; i < kKeyLength; ++i) {
    uint8_t unused = 0;
    if (!hexValue(value[i], unused)) {
      return false;
    }
  }
  return true;
}

bool DeviceAuth::constantTimeEquals(const char* a, const char* b,
                                    size_t length) {
  if (a == nullptr || b == nullptr) {
    return false;
  }
  uint8_t difference = 0;
  for (size_t i = 0; i < length; ++i) {
    difference |= static_cast<uint8_t>(static_cast<unsigned char>(a[i]) ^
                                       static_cast<unsigned char>(b[i]));
  }
  return difference == 0;
}

bool DeviceAuth::writeBounded(char* destination, size_t capacity,
                              const char* value) {
  if (destination == nullptr || value == nullptr || capacity == 0) {
    return false;
  }
  const size_t length = std::strlen(value);
  if (length + 1u > capacity) {
    destination[0] = '\0';
    return false;
  }
  std::memcpy(destination, value, length + 1u);
  return true;
}

bool DeviceAuth::generateSetupKey(uint32_t entropyA, uint32_t entropyB) {
  uint32_t state = entropyA ^ entropyB ^ 0x9E3779B9u;
  if (state == 0) {
    state = 0xA5A5A5A5u;
  }
  for (uint8_t word = 0; word < 4u; ++word) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    const uint32_t value = state ^ (static_cast<uint32_t>(word) * 0x85EBCA6Bu);
    std::snprintf(setupKey_ + word * 8u, 9u, "%08x", static_cast<unsigned>(value));
  }
  setupKey_[kKeyLength] = '\0';
  return isHex32(setupKey_);
}

bool DeviceAuth::setSetupKey(const char* key) {
  if (!isHex32(key)) {
    return false;
  }
  std::memcpy(setupKey_, key, kKeyLength + 1u);
  return true;
}

bool DeviceAuth::verifySetupKey(const char* key) const {
  if (!isHex32(key) || setupKey_[0] == '\0') {
    return false;
  }
  return constantTimeEquals(setupKey_, key, kKeyLength);
}

bool DeviceAuth::validWifiCredentials(const char* ssid, const char* password) {
  if (ssid == nullptr || password == nullptr) {
    return false;
  }
  const size_t ssidLength = std::strlen(ssid);
  const size_t passwordLength = std::strlen(password);
  return ssidLength >= 1u && ssidLength <= 32u && passwordLength >= 8u &&
         passwordLength <= 63u;
}

bool DeviceAuth::setWifiCredentials(const char* ssid, const char* password) {
  if (!validWifiCredentials(ssid, password)) {
    return false;
  }
  if (!writeBounded(wifiSsid_, sizeof(wifiSsid_), ssid) ||
      !writeBounded(wifiPassword_, sizeof(wifiPassword_), password)) {
    return false;
  }
  hasWifi_ = true;
  return true;
}

void DeviceAuth::clearWifiCredentials() {
  wifiSsid_[0] = '\0';
  wifiPassword_[0] = '\0';
  hasWifi_ = false;
}

bool DeviceAuth::setWallClock(int64_t epochMs) {
  if (epochMs <= 0) {
    return false;
  }
  wallClockEpochMs_ = epochMs;
  wallClockValid_ = true;
  return true;
}

size_t augmentTelemetryJson(const char* telemetryJson, DeviceTransport transport,
                            uint32_t deviceTimeMs, const DeviceAuth& auth,
                            char* out, size_t capacity) {
  if (telemetryJson == nullptr || out == nullptr || capacity == 0) {
    return 0;
  }
  const size_t length = std::strlen(telemetryJson);
  if (length == 0 || telemetryJson[length - 1u] != '}' ||
      length + 220u > capacity) {
    return 0;
  }
  std::memcpy(out, telemetryJson, length - 1u);
  size_t cursor = length - 1u;
  const int written = std::snprintf(
      out + cursor, capacity - cursor,
      ",\"transport\":\"%s\",\"commissioned\":%s,"
      "\"wallClockValid\":%s,\"wallClockEpochMs\":%lld,"
      "\"deviceTimeMs\":%lu}",
      deviceTransportName(transport), auth.commissioned() ? "true" : "false",
      auth.wallClockValid() ? "true" : "false",
      static_cast<long long>(auth.wallClockEpochMs()),
      static_cast<unsigned long>(deviceTimeMs));
  if (written <= 0 || static_cast<size_t>(written) >= capacity - cursor) {
    out[0] = '\0';
    return 0;
  }
  return cursor + static_cast<size_t>(written);
}

}  // namespace agrirover
