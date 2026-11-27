#pragma once

#include <cstddef>
#include <cstdint>

#include "agrirover/rover.h"

namespace agrirover {

enum class HttpMethod : uint8_t { Get = 0, Post };

enum class ApiStatus : uint16_t {
  Ok = 200,
  BadRequest = 400,
  Unauthorized = 401,
  Forbidden = 403,
  NotFound = 404,
  TooManyRequests = 429,
  ServerError = 500
};

struct ApiRequest {
  HttpMethod method = HttpMethod::Get;
  const char* path = "";
  const char* body = "";
  size_t bodyLength = 0;
  const char* sessionToken = nullptr;
  uint32_t clientId = 0;
  uint32_t nowMs = 0;
};

struct ApiResponse {
  ApiStatus status = ApiStatus::Ok;
  char body[2048];
  size_t length = 0;
};

const char* modeName(Mode mode);
const char* armingName(Arming arming);
const char* autoStateName(AutoState state);
const char* faultName(FaultCode fault);
const char* movementName(Movement movement);

// Compact, fixed-buffer JSON. No dynamic allocation and no string injection:
// every value is an enum name, a boolean or a bounded number.
size_t telemetryJson(const Telemetry& telemetry, char* out, size_t capacity);

// Strict `key=value&key=value` parser. Unknown keys, duplicates, malformed
// numbers and out-of-range values are rejected. Separators: '&' or '\n'.
bool parseCommandBody(const char* body, size_t length, Command& out,
                      char csrf[33]);

// Transport-independent API policy. The transport supplies the authenticated
// session token; this class owns sessions, CSRF comparison and rate limiting.
// Tokens are runtime-generated and are NOT a substitute for TLS.
class ApiGateway {
 public:
  static constexpr size_t kMaxBodyLength = 256;
  static constexpr uint8_t kSessionCount = 4;
  static constexpr uint8_t kBucketCount = 8;

  explicit ApiGateway(Rover& rover, uint32_t sessionTimeoutMs = 60000u,
                      uint16_t maxRequestsPerWindow = 300u,
                      uint32_t rateWindowMs = 10000u);

  bool issueSession(uint32_t clientId, uint32_t nowMs, char token[33]);
  bool sessionValid(const char* token, uint32_t clientId, uint32_t nowMs) const;
  ApiResponse handle(const ApiRequest& request);

 private:
  struct Session {
    bool active = false;
    uint32_t clientId = 0;
    uint32_t issuedAt = 0;
    char token[33] = {};
  };

  struct RateBucket {
    uint32_t windowStart = 0;
    uint16_t count = 0;
  };

  int findSession(const char* token, uint32_t clientId, uint32_t nowMs) const;
  bool rateAllowed(uint32_t clientId, uint32_t nowMs);
  ApiResponse error(ApiStatus status) const;
  ApiResponse stateResponse() const;
  ApiResponse sessionResponse(uint32_t clientId, uint32_t nowMs);
  ApiResponse commandResponse(const ApiRequest& request);
  ApiResponse heartbeatResponse(const ApiRequest& request);

  Rover& rover_;
  uint32_t sessionTimeoutMs_;
  uint16_t maxRequestsPerWindow_;
  uint32_t rateWindowMs_;
  Session sessions_[kSessionCount];
  RateBucket buckets_[kBucketCount];
  uint32_t tokenCounter_ = 0;
};

}  // namespace agrirover
