#include "embedded_server.h"

#include <LittleFS.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace agrirover;

namespace {
constexpr uint32_t kClientId = 1u;
constexpr size_t kMaxRequestBody = 320u;
constexpr size_t kMaxTelemetryBody = 4096u;
constexpr size_t kMaxCsvBody = 8192u;

bool startsWith(const String& value, const char* prefix) {
  return static_cast<size_t>(value.length()) >= std::strlen(prefix) &&
         value.startsWith(prefix);
}

bool floatArg(const String& value, float& out) {
  if (value.length() == 0 || value.length() > 24) {
    return false;
  }
  char buffer[25] = {};
  std::memcpy(buffer, value.c_str(), static_cast<size_t>(value.length()));
  char* end = nullptr;
  const float parsed = std::strtof(buffer, &end);
  if (end == buffer || *end != '\0') {
    return false;
  }
  out = parsed;
  return true;
}

bool uint32Arg(const String& value, uint32_t& out) {
  if (value.length() == 0 || value.length() > 10) {
    return false;
  }
  uint32_t parsed = 0;
  for (size_t i = 0; i < static_cast<size_t>(value.length()); ++i) {
    const char c = value.charAt(i);
    if (c < '0' || c > '9') {
      return false;
    }
    const uint32_t digit = static_cast<uint32_t>(c - '0');
    if (parsed > (0xFFFFFFFFu - digit) / 10u) {
      return false;
    }
    parsed = parsed * 10u + digit;
  }
  out = parsed;
  return true;
}
}  // namespace

EmbeddedServer::EmbeddedServer(Rover& rover, ApiGateway& gateway,
                               DeviceAuth& auth, DeviceCalibration& calibration,
                               EspPersistence& persistence, EspNetwork& network,
                               IHistorySource* history,
                               uint32_t& commandSequence)
    : rover_(rover),
      gateway_(gateway),
      auth_(auth),
      calibration_(calibration),
      persistence_(persistence),
      network_(network),
      history_(history),
      commandSequence_(commandSequence) {}

bool EmbeddedServer::begin() {
  server_.on("/", HTTP_GET, [this]() { handleRoot(); });
  server_.on("/index.html", HTTP_GET, [this]() { handleRoot(); });
  server_.on("/style.css", HTTP_GET,
             [this]() { handleAsset("/style.css", "text/css"); });
  server_.on("/app.js", HTTP_GET,
             [this]() { handleAsset("/app.js", "application/javascript"); });
  server_.on("/api/health", HTTP_GET, [this]() { handleHealth(); });
  server_.on("/api/state", HTTP_GET, [this]() { handleState(); });
  server_.on("/api/session", HTTP_POST, [this]() { handleSession(); });
  server_.on("/api/command", HTTP_POST, [this]() { handleCommand(); });
  server_.on("/api/heartbeat", HTTP_POST, [this]() { handleHeartbeat(); });
  server_.on("/api/provision", HTTP_POST, [this]() { handleProvision(); });
  server_.on("/api/time", HTTP_POST, [this]() { handleTimeSync(); });
  server_.on("/api/calibration", HTTP_GET,
             [this]() { handleCalibration(); });
  server_.on("/api/calibration", HTTP_POST,
             [this]() { handleCalibration(); });
  server_.on("/api/history.csv", HTTP_GET, [this]() { handleHistoryCsv(); });
  server_.onNotFound([this]() { sendError(404, "not_found"); });
  server_.begin();
  return true;
}

void EmbeddedServer::handleClient() { server_.handleClient(); }

void EmbeddedServer::setSecurityHeaders() {
  server_.sendHeader(F("Cache-Control"), F("no-store"));
  server_.sendHeader(F("X-Content-Type-Options"), F("nosniff"));
  server_.sendHeader(F("X-Frame-Options"), F("DENY"));
  server_.sendHeader(F("Referrer-Policy"), F("no-referrer"));
  server_.sendHeader(
      F("Content-Security-Policy"),
      F("default-src 'self'; script-src 'self'; style-src 'self'; img-src 'self' data:"));
}

void EmbeddedServer::sendJson(int status, const char* body) {
  setSecurityHeaders();
  server_.send(status, F("application/json"), body);
}

void EmbeddedServer::sendError(int status, const char* code) {
  char body[96];
  std::snprintf(body, sizeof(body), "{\"error\":\"%s\"}", code);
  sendJson(status, body);
}

bool EmbeddedServer::originAllowed() const {
  if (!server_.hasHeader(F("Origin"))) {
    return true;
  }
  const String origin = server_.header(F("Origin"));
  const String host = server_.hostHeader();
  if (host.length() == 0) {
    return false;
  }
  String expected = F("http://");
  expected += host;
  if (origin == expected) {
    return true;
  }
  expected = F("https://");
  expected += host;
  return origin == expected;
}

bool EmbeddedServer::requestedWithAllowed() const {
  return server_.hasHeader(F("X-Requested-With")) &&
         server_.header(F("X-Requested-With")) == F("XMLHttpRequest");
}

bool EmbeddedServer::sessionToken(char token[33]) const {
  const String cookie = server_.header(F("Cookie"));
  return cookieToken(cookie.c_str(), token);
}

bool EmbeddedServer::authorized(char token[33]) const {
  return sessionToken(token) &&
         gateway_.sessionValid(token, kClientId, millis());
}

bool EmbeddedServer::readBody(char* out, size_t capacity, size_t& length) {
  length = 0;
  if (out == nullptr || capacity == 0 ||
      !startsWith(server_.header(F("Content-Type")),
                  "application/x-www-form-urlencoded")) {
    return false;
  }

  char* cursor = out;
  size_t remaining = capacity;
  const int args = server_.args();
  for (int i = 0; i < args; ++i) {
    const String name = server_.argName(i);
    const String value = server_.arg(i);
    const size_t needed = static_cast<size_t>(name.length()) +
                          static_cast<size_t>(value.length()) + 2u;
    if (needed > remaining || name.length() == 0) {
      return false;
    }
    std::memcpy(cursor, name.c_str(), static_cast<size_t>(name.length()));
    cursor += name.length();
    *cursor++ = '=';
    std::memcpy(cursor, value.c_str(), static_cast<size_t>(value.length()));
    cursor += value.length();
    *cursor++ = i + 1 < args ? '&' : '\0';
    remaining -= needed;
  }
  length = static_cast<size_t>(cursor - out);
  if (args == 0) {
    out[0] = '\0';
  }
  return validFormBody(out, length) && length <= ApiGateway::kMaxBodyLength;
}

void EmbeddedServer::handleRoot() { handleAsset("/index.html", "text/html"); }

void EmbeddedServer::handleAsset(const char* path, const char* contentType) {
  setSecurityHeaders();
  if (!LittleFS.exists(path)) {
    server_.send(200, F("text/html"),
                 F("<!doctype html><title>AgriRover</title><p>Dashboard "
                   "files missing. Build the LittleFS image.</p>"));
    return;
  }
  File file = LittleFS.open(path, "r");
  if (!file) {
    server_.send(500, F("text/plain"), F("dashboard file unavailable"));
    return;
  }
  server_.streamFile(file, contentType);
}

void EmbeddedServer::handleHealth() {
  char body[160];
  std::snprintf(body, sizeof(body),
                "{\"status\":\"ok\",\"transport\":\"%s\",\"commissioned\":%s}",
                deviceTransportName(DeviceTransport::DeviceUncommissioned),
                auth_.commissioned() ? "true" : "false");
  sendJson(200, body);
}

void EmbeddedServer::handleState() {
  ApiRequest request;
  request.method = HttpMethod::Get;
  request.path = "/api/state";
  request.nowMs = millis();
  const ApiResponse response = gateway_.handle(request);
  if (response.status != ApiStatus::Ok) {
    sendJson(static_cast<int>(response.status), response.body);
    return;
  }

  char augmented[kMaxTelemetryBody];
  size_t length = augmentTelemetryJson(
      response.body, DeviceTransport::DeviceUncommissioned, request.nowMs,
      auth_, augmented, sizeof(augmented));
  if (length == 0) {
    sendError(500, "server_error");
    return;
  }

  if (history_ != nullptr) {
    char history[kMaxTelemetryBody - 512u];
    const size_t historyLength = history_->recentJson(history, sizeof(history));
    if (historyLength > 0 && length + historyLength + 20u < sizeof(augmented)) {
      augmented[length - 1u] = '\0';
      --length;
      const int written = std::snprintf(augmented + length,
                                        sizeof(augmented) - length,
                                        ",\"history\":%s}", history);
      if (written > 0 &&
          static_cast<size_t>(written) < sizeof(augmented) - length) {
        // snprintf wrote the terminating NUL; no further length use is needed.
      } else {
        augmented[length++] = '}';
        augmented[length] = '\0';
      }
    }
  }

  sendJson(200, augmented);
}

void EmbeddedServer::handleSession() {
  if (!originAllowed() || !requestedWithAllowed()) {
    sendError(403, "forbidden");
    return;
  }
  const String key = server_.arg(F("key"));
  if (!auth_.verifySetupKey(key.c_str())) {
    sendError(401, "unauthorized");
    return;
  }

  ApiRequest request;
  request.method = HttpMethod::Post;
  request.path = "/api/session";
  request.nowMs = millis();
  const ApiResponse response = gateway_.handle(request);
  if (response.status != ApiStatus::Ok) {
    sendJson(static_cast<int>(response.status), response.body);
    return;
  }

  const char* marker = std::strstr(response.body, "\"token\":\"");
  char token[33];
  if (marker == nullptr || std::strlen(marker) < 44u) {
    sendError(500, "server_error");
    return;
  }
  std::memcpy(token, marker + 10u, 32u);
  token[32] = '\0';
  if (!gateway_.sessionValid(token, kClientId, request.nowMs)) {
    sendError(500, "server_error");
    return;
  }

  String cookie = F("agrirover_session=");
  cookie += token;
  cookie += F("; Path=/; HttpOnly; SameSite=Strict");
  setSecurityHeaders();
  server_.sendHeader(F("Set-Cookie"), cookie);
  server_.send(200, F("application/json"), F("{\"expiresInMs\":60000}"));
}

void EmbeddedServer::handleCommand() {
  if (!originAllowed() || !requestedWithAllowed()) {
    sendError(403, "forbidden");
    return;
  }
  char token[33];
  if (!authorized(token)) {
    sendError(401, "unauthorized");
    return;
  }

  char body[kMaxRequestBody];
  size_t bodyLength = 0;
  if (!readBody(body, sizeof(body), bodyLength)) {
    sendError(400, "bad_request");
    return;
  }

  char prepared[sizeof(body) + 64u];
  const uint32_t id = nextEspCommandId(commandSequence_);
  if (!prepareCommandBody(body, bodyLength, prepared, sizeof(prepared), id,
                          token)) {
    sendError(400, "bad_request");
    return;
  }

  ApiRequest request;
  request.method = HttpMethod::Post;
  request.path = "/api/command";
  request.body = prepared;
  request.bodyLength = std::strlen(prepared);
  request.sessionToken = token;
  request.clientId = kClientId;
  request.nowMs = millis();
  const ApiResponse response = gateway_.handle(request);
  sendJson(static_cast<int>(response.status), response.body);
}

void EmbeddedServer::handleHeartbeat() {
  if (!originAllowed() || !requestedWithAllowed()) {
    sendError(403, "forbidden");
    return;
  }
  char token[33];
  if (!authorized(token)) {
    sendError(401, "unauthorized");
    return;
  }

  char body[64];
  const int written = std::snprintf(body, sizeof(body), "csrf=%s", token);
  if (written <= 0) {
    sendError(400, "bad_request");
    return;
  }
  ApiRequest request;
  request.method = HttpMethod::Post;
  request.path = "/api/heartbeat";
  request.body = body;
  request.bodyLength = static_cast<size_t>(written);
  request.sessionToken = token;
  request.clientId = kClientId;
  request.nowMs = millis();
  const ApiResponse response = gateway_.handle(request);
  sendJson(static_cast<int>(response.status), response.body);
}

void EmbeddedServer::handleProvision() {
  if (!originAllowed() || !requestedWithAllowed()) {
    sendError(403, "forbidden");
    return;
  }
  char token[33];
  if (!authorized(token)) {
    sendError(401, "unauthorized");
    return;
  }

  const String ssid = server_.arg(F("ssid"));
  const String password = server_.arg(F("password"));
  if (!auth_.setWifiCredentials(ssid.c_str(), password.c_str()) ||
      !persistence_.saveAuth(auth_)) {
    sendError(400, "bad_request");
    return;
  }
  network_.applyCredentials(millis());
  sendJson(200, "{\"provisioned\":true,\"applied\":true}");
}

void EmbeddedServer::handleTimeSync() {
  if (!originAllowed() || !requestedWithAllowed()) {
    sendError(403, "forbidden");
    return;
  }
  char token[33];
  if (!authorized(token)) {
    sendError(401, "unauthorized");
    return;
  }
  const String value = server_.arg(F("epochMs"));
  uint32_t seconds = 0;
  if (!uint32Arg(value, seconds) ||
      !auth_.setWallClock(static_cast<int64_t>(seconds) * 1000)) {
    sendError(400, "bad_request");
    return;
  }
  sendJson(200, "{\"wallClock\":true}");
}

void EmbeddedServer::handleCalibration() {
  if (!originAllowed() || !requestedWithAllowed()) {
    sendError(403, "forbidden");
    return;
  }
  char token[33];
  if (!authorized(token)) {
    sendError(401, "unauthorized");
    return;
  }

  if (server_.method() == HTTP_GET) {
    if (!calibration_.staged()) {
      sendJson(200, "{\"staged\":false,\"applied\":false}");
      return;
    }
    const DeviceCalibration::Values& values = calibration_.values();
    char body[320];
    std::snprintf(body, sizeof(body),
                  "{\"staged\":true,\"applied\":false,"
                  "\"moistureTargetPct\":%.3f,\"moistureHysteresisPct\":%.3f,"
                  "\"irrigationNominalMs\":%lu,\"irrigationMaxMs\":%lu,"
                  "\"irrigationCooldownMs\":%lu,\"obstacleStopCm\":%.3f,"
                  "\"lowBatteryV\":%.3f,\"sensorTimeoutMs\":%lu}",
                  static_cast<double>(values.moistureTargetPct),
                  static_cast<double>(values.moistureHysteresisPct),
                  static_cast<unsigned long>(values.irrigationNominalMs),
                  static_cast<unsigned long>(values.irrigationMaxMs),
                  static_cast<unsigned long>(values.irrigationCooldownMs),
                  static_cast<double>(values.obstacleStopCm),
                  static_cast<double>(values.lowBatteryV),
                  static_cast<unsigned long>(values.sensorTimeoutMs));
    sendJson(200, body);
    return;
  }

  if (server_.method() != HTTP_POST) {
    sendError(404, "not_found");
    return;
  }

  DeviceCalibration::Values values{};
  const bool parsed =
      floatArg(server_.arg(F("moistureTargetPct")), values.moistureTargetPct) &&
      floatArg(server_.arg(F("moistureHysteresisPct")),
               values.moistureHysteresisPct) &&
      uint32Arg(server_.arg(F("irrigationNominalMs")),
                values.irrigationNominalMs) &&
      uint32Arg(server_.arg(F("irrigationMaxMs")), values.irrigationMaxMs) &&
      uint32Arg(server_.arg(F("irrigationCooldownMs")),
                values.irrigationCooldownMs) &&
      floatArg(server_.arg(F("obstacleStopCm")), values.obstacleStopCm) &&
      floatArg(server_.arg(F("lowBatteryV")), values.lowBatteryV) &&
      uint32Arg(server_.arg(F("sensorTimeoutMs")), values.sensorTimeoutMs);
  if (!parsed || !calibration_.stage(values) ||
      !persistence_.saveCalibration(calibration_)) {
    sendError(400, "bad_request");
    return;
  }
  sendJson(200, "{\"staged\":true,\"applied\":false}");
}

void EmbeddedServer::handleHistoryCsv() {
  char token[33];
  if (!authorized(token)) {
    sendError(401, "unauthorized");
    return;
  }
  if (history_ == nullptr) {
    sendError(404, "not_found");
    return;
  }
  char csv[kMaxCsvBody];
  const size_t length = history_->csv(csv, sizeof(csv));
  if (length == 0) {
    sendError(500, "server_error");
    return;
  }
  setSecurityHeaders();
  server_.sendHeader(F("Content-Disposition"),
                     F("attachment; filename=\"agrirover-samples.csv\""));
  server_.send(200, F("text/csv"), csv);
}
