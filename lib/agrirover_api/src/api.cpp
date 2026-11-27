#include "agrirover/api.h"

#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

namespace agrirover {
namespace {

bool appendFmt(char*& cursor, size_t& remaining, const char* format, ...) {
  va_list args;
  va_start(args, format);
  const int written = std::vsnprintf(cursor, remaining, format, args);
  va_end(args);
  if (written < 0 || static_cast<size_t>(written) >= remaining) {
    return false;
  }
  cursor += written;
  remaining -= static_cast<size_t>(written);
  return true;
}

const char* boolJson(bool value) { return value ? "true" : "false"; }

bool parseU32(const char* text, uint32_t& out) {
  if (text == nullptr || *text == '\0') {
    return false;
  }
  errno = 0;
  char* end = nullptr;
  const unsigned long value = std::strtoul(text, &end, 10);
  if (errno == ERANGE || end == text || *end != '\0' ||
      value > std::numeric_limits<uint32_t>::max()) {
    return false;
  }
  out = static_cast<uint32_t>(value);
  return true;
}

bool parseBool01(const char* text, bool& out) {
  if (std::strcmp(text, "0") == 0) {
    out = false;
    return true;
  }
  if (std::strcmp(text, "1") == 0) {
    out = true;
    return true;
  }
  return false;
}

bool parseMode(const char* text, Mode& out) {
  if (std::strcmp(text, "manual") == 0) {
    out = Mode::Manual;
  } else if (std::strcmp(text, "autonomous") == 0) {
    out = Mode::Autonomous;
  } else if (std::strcmp(text, "monitor") == 0) {
    out = Mode::Monitor;
  } else {
    return false;
  }
  return true;
}

bool parseMovement(const char* text, Movement& out) {
  if (std::strcmp(text, "stopped") == 0) {
    out = Movement::Stopped;
  } else if (std::strcmp(text, "forward") == 0) {
    out = Movement::Forward;
  } else if (std::strcmp(text, "reverse") == 0) {
    out = Movement::Reverse;
  } else if (std::strcmp(text, "left") == 0) {
    out = Movement::Left;
  } else if (std::strcmp(text, "right") == 0) {
    out = Movement::Right;
  } else {
    return false;
  }
  return true;
}

bool channelJson(char*& cursor, size_t& remaining, const char* name,
                 const SensorChannel& channel) {
  return appendFmt(cursor, remaining,
                   "\"%s\":{\"valid\":%s,\"value\":%.2f,\"timestampMs\":%lu},",
                   name, boolJson(channel.valid), static_cast<double>(channel.value),
                   static_cast<unsigned long>(channel.timestampMs));
}

bool npkJson(char*& cursor, size_t& remaining, const NpkReading& npk) {
  return appendFmt(
      cursor, remaining,
      "\"npk\":{\"valid\":%s,\"n\":%u,\"p\":%u,\"k\":%u,\"timestampMs\":%lu},",
      boolJson(npk.valid), static_cast<unsigned>(npk.nitrogen),
      static_cast<unsigned>(npk.phosphorus), static_cast<unsigned>(npk.potassium),
      static_cast<unsigned long>(npk.timestampMs));
}

}  // namespace

const char* modeName(Mode mode) {
  switch (mode) {
    case Mode::Manual: return "manual";
    case Mode::Autonomous: return "autonomous";
    case Mode::Monitor: return "monitor";
    case Mode::Fault: return "fault";
    default: return "unknown";
  }
}

const char* armingName(Arming arming) {
  switch (arming) {
    case Arming::Disarmed: return "disarmed";
    case Arming::Armed: return "armed";
    case Arming::FaultLatched: return "fault_latched";
    case Arming::EmergencyStopped: return "emergency_stopped";
    default: return "unknown";
  }
}

const char* autoStateName(AutoState state) {
  switch (state) {
    case AutoState::Disarmed: return "Disarmed";
    case AutoState::Idle: return "Idle";
    case AutoState::Preflight: return "Preflight";
    case AutoState::Navigating: return "Navigating";
    case AutoState::ObstacleStopped: return "ObstacleStopped";
    case AutoState::Settling: return "Settling";
    case AutoState::DeployingProbe: return "DeployingProbe";
    case AutoState::WaitingForSample: return "WaitingForSample";
    case AutoState::EvaluatingSoil: return "EvaluatingSoil";
    case AutoState::Irrigating: return "Irrigating";
    case AutoState::SoakDelay: return "SoakDelay";
    case AutoState::RetractingProbe: return "RetractingProbe";
    case AutoState::SampleComplete: return "SampleComplete";
    case AutoState::MissionComplete: return "MissionComplete";
    case AutoState::Fault: return "Fault";
    case AutoState::EmergencyStopped: return "EmergencyStopped";
    default: return "Unknown";
  }
}

const char* faultName(FaultCode fault) {
  switch (fault) {
    case FaultCode::None: return "none";
    case FaultCode::ConfigInvalid: return "config_invalid";
    case FaultCode::NotCommissioned: return "not_commissioned";
    case FaultCode::EmergencyStop: return "emergency_stop";
    case FaultCode::ActuatorFailure: return "actuator_failure";
    case FaultCode::WatchdogTimeout: return "watchdog_timeout";
    case FaultCode::LinkTimeout: return "link_timeout";
    case FaultCode::WifiLostDuringManual: return "wifi_lost_during_manual";
    case FaultCode::LowBattery: return "low_battery";
    case FaultCode::UltrasonicTimeout: return "ultrasonic_timeout";
    case FaultCode::InvalidSensorData: return "invalid_sensor_data";
    case FaultCode::ObstacleDetected: return "obstacle_detected";
    case FaultCode::ProbeDeployed: return "probe_deployed";
    case FaultCode::ProbePositionUnknown: return "probe_position_unknown";
    case FaultCode::ProbeRetractFailure: return "probe_retract_failure";
    case FaultCode::ActuatorConflict: return "actuator_conflict";
    case FaultCode::PumpOverrun: return "pump_overrun";
    case FaultCode::MissionTimeout: return "mission_timeout";
    case FaultCode::InvalidCommand: return "invalid_command";
    default: return "unknown";
  }
}

const char* movementName(Movement movement) {
  switch (movement) {
    case Movement::Stopped: return "stopped";
    case Movement::Forward: return "forward";
    case Movement::Reverse: return "reverse";
    case Movement::Left: return "left";
    case Movement::Right: return "right";
    default: return "unknown";
  }
}

size_t telemetryJson(const Telemetry& t, char* out, size_t capacity) {
  if (out == nullptr || capacity == 0) {
    return 0;
  }
  char* cursor = out;
  size_t remaining = capacity;
  bool ok = appendFmt(
      cursor, remaining,
      "{\"mode\":\"%s\",\"arming\":\"%s\",\"autoState\":\"%s\","
      "\"fault\":\"%s\",\"faultLatched\":%s,\"movement\":\"%s\","
      "\"pump\":%s,\"probeDeploy\":%s,\"probeKnown\":%s,",
      modeName(t.mode), armingName(t.arming), autoStateName(t.autoState),
      faultName(t.fault), boolJson(t.faultLatched),
      movementName(t.commanded.movement), boolJson(t.commanded.pump),
      boolJson(t.commanded.probeDeploy),
      boolJson(t.confirmed.probeRetracted));

  ok = ok && channelJson(cursor, remaining, "moisture", t.sensors.moisture);
  ok = ok && channelJson(cursor, remaining, "temperature", t.sensors.temperature);
  ok = ok && channelJson(cursor, remaining, "distance", t.sensors.distance);
  ok = ok && channelJson(cursor, remaining, "battery", t.sensors.battery);
  ok = ok && npkJson(cursor, remaining, t.sensors.npk);

  ok = ok && appendFmt(
                 cursor, remaining,
                 "\"confirmed\":{\"motorsStopped\":%s,\"pumpOff\":%s,"
                 "\"probeRetracted\":%s},\"samples\":%u,"
                 "\"pumpRuntimeMs\":%lu,\"missionElapsedMs\":%lu,"
                 "\"link\":%s,\"heartbeat\":%s,\"actuatorError\":%s,"
                 "\"lastCommandRejected\":%s}",
                 boolJson(t.confirmed.motorsStopped),
                 boolJson(t.confirmed.pumpOff),
                 boolJson(t.confirmed.probeRetracted),
                 static_cast<unsigned>(t.samplesCollected),
                 static_cast<unsigned long>(t.pumpRuntimeMs),
                 static_cast<unsigned long>(t.missionElapsedMs),
                 boolJson(t.linkConnected), boolJson(t.heartbeatCurrent),
                 boolJson(t.actuatorError), boolJson(t.lastCommandRejected));

  if (!ok) {
    out[0] = '\0';
    return 0;
  }
  return static_cast<size_t>(cursor - out);
}

bool parseCommandBody(const char* body, size_t length, Command& out,
                      char csrf[33]) {
  constexpr size_t kMaxLength = 256;
  if (body == nullptr || length > kMaxLength || csrf == nullptr) {
    return false;
  }

  char local[kMaxLength + 1];
  std::memcpy(local, body, length);
  local[length] = '\0';

  out = Command{};
  csrf[0] = '\0';
  uint32_t seen = 0;
  char* cursor = local;

  while (*cursor != '\0') {
    char* end = cursor;
    while (*end != '\0' && *end != '&' && *end != '\n') {
      ++end;
    }
    const char separator = *end;
    *end = '\0';

    char* equals = std::strchr(cursor, '=');
    if (equals == nullptr || equals == cursor) {
      return false;
    }
    *equals = '\0';
    const char* key = cursor;
    const char* value = equals + 1;

    uint32_t bit = 0;
    if (std::strcmp(key, "id") == 0) {
      bit = 1u << 0;
    } else if (std::strcmp(key, "mode") == 0) {
      bit = 1u << 1;
    } else if (std::strcmp(key, "movement") == 0) {
      bit = 1u << 2;
    } else if (std::strcmp(key, "pwm") == 0) {
      bit = 1u << 3;
    } else if (std::strcmp(key, "probe") == 0) {
      bit = 1u << 4;
    } else if (std::strcmp(key, "arm") == 0) {
      bit = 1u << 5;
    } else if (std::strcmp(key, "disarm") == 0) {
      bit = 1u << 6;
    } else if (std::strcmp(key, "estop") == 0) {
      bit = 1u << 7;
    } else if (std::strcmp(key, "release") == 0) {
      bit = 1u << 8;
    } else if (std::strcmp(key, "recover") == 0) {
      bit = 1u << 9;
    } else if (std::strcmp(key, "mission") == 0) {
      bit = 1u << 10;
    } else if (std::strcmp(key, "csrf") == 0) {
      bit = 1u << 11;
    } else {
      return false;  // unknown key
    }
    if ((seen & bit) != 0) {
      return false;  // duplicate key
    }
    seen |= bit;

    bool parsed = false;
    switch (bit) {
      case 1u << 0:
        parsed = parseU32(value, out.id);
        break;
      case 1u << 1:
        parsed = parseMode(value, out.mode);
        break;
      case 1u << 2:
        parsed = parseMovement(value, out.movement);
        break;
      case 1u << 3: {
        uint32_t pwm = 0;
        parsed = parseU32(value, pwm) && pwm <= 255u;
        if (parsed) {
          out.pwm = static_cast<uint8_t>(pwm);
        }
        break;
      }
      case 1u << 4:
        parsed = parseBool01(value, out.probeDeploy);
        break;
      case 1u << 5:
        parsed = parseBool01(value, out.arm);
        break;
      case 1u << 6:
        parsed = parseBool01(value, out.disarm);
        break;
      case 1u << 7:
        parsed = parseBool01(value, out.emergencyStop);
        break;
      case 1u << 8:
        parsed = parseBool01(value, out.releaseEstop);
        break;
      case 1u << 9:
        parsed = parseBool01(value, out.recover);
        break;
      case 1u << 10:
        parsed = parseBool01(value, out.startMission);
        break;
      case 1u << 11: {
        const size_t tokenLength = std::strlen(value);
        if (tokenLength == 0 || tokenLength >= 33) {
          return false;
        }
        std::memcpy(csrf, value, tokenLength + 1);
        parsed = true;
        break;
      }
      default:
        return false;
    }
    if (!parsed) {
      return false;
    }

    if (separator == '\0') {
      break;
    }
    cursor = end + 1;
  }
  return true;
}

ApiGateway::ApiGateway(Rover& rover, uint32_t sessionTimeoutMs,
                       uint16_t maxRequestsPerWindow, uint32_t rateWindowMs)
    : rover_(rover),
      sessionTimeoutMs_(sessionTimeoutMs),
      maxRequestsPerWindow_(maxRequestsPerWindow),
      rateWindowMs_(rateWindowMs) {}

bool ApiGateway::issueSession(uint32_t clientId, uint32_t nowMs, char token[33]) {
  if (token == nullptr) {
    return false;
  }
  int slot = -1;
  for (uint8_t i = 0; i < kSessionCount; ++i) {
    if (!sessions_[i].active ||
        nowMs - sessions_[i].issuedAt >= sessionTimeoutMs_) {
      slot = i;
      break;
    }
  }
  if (slot < 0) {
    return false;
  }

  uint32_t state = ++tokenCounter_ ^ nowMs ^ (clientId * 0x9E3779B9u) ^
                   static_cast<uint32_t>(reinterpret_cast<uintptr_t>(this));
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  const uint32_t second = state ^ 0xA5A5A5A5u;
  std::snprintf(token, 33, "%08x%08x", static_cast<unsigned>(state),
                static_cast<unsigned>(second));

  sessions_[slot].active = true;
  sessions_[slot].clientId = clientId;
  sessions_[slot].issuedAt = nowMs;
  std::memcpy(sessions_[slot].token, token, 33);
  return true;
}

bool ApiGateway::sessionValid(const char* token, uint32_t clientId,
                              uint32_t nowMs) const {
  return findSession(token, clientId, nowMs) >= 0;
}

int ApiGateway::findSession(const char* token, uint32_t clientId,
                            uint32_t nowMs) const {
  if (token == nullptr || token[0] == '\0') {
    return -1;
  }
  for (uint8_t i = 0; i < kSessionCount; ++i) {
    if (sessions_[i].active && sessions_[i].clientId == clientId &&
        nowMs - sessions_[i].issuedAt < sessionTimeoutMs_ &&
        std::strcmp(sessions_[i].token, token) == 0) {
      return i;
    }
  }
  return -1;
}

bool ApiGateway::rateAllowed(uint32_t clientId, uint32_t nowMs) {
  RateBucket& bucket = buckets_[clientId % kBucketCount];
  if (bucket.count == 0u || nowMs - bucket.windowStart >= rateWindowMs_) {
    bucket.windowStart = nowMs;
    bucket.count = 0u;
  }
  ++bucket.count;
  return bucket.count <= maxRequestsPerWindow_;
}

ApiResponse ApiGateway::error(ApiStatus status) const {
  ApiResponse response;
  response.status = status;
  const char* text = status == ApiStatus::BadRequest        ? "bad_request"
                     : status == ApiStatus::Unauthorized   ? "unauthorized"
                     : status == ApiStatus::Forbidden      ? "forbidden"
                     : status == ApiStatus::NotFound       ? "not_found"
                     : status == ApiStatus::TooManyRequests ? "rate_limited"
                                                            : "server_error";
  const int written = std::snprintf(response.body, sizeof(response.body),
                                    "{\"error\":\"%s\"}", text);
  response.length = written > 0 ? static_cast<size_t>(written) : 0u;
  return response;
}

ApiResponse ApiGateway::stateResponse() const {
  ApiResponse response;
  response.length = telemetryJson(rover_.telemetry(), response.body,
                                  sizeof(response.body));
  if (response.length == 0) {
    return error(ApiStatus::ServerError);
  }
  return response;
}

ApiResponse ApiGateway::sessionResponse(uint32_t clientId, uint32_t nowMs) {
  char token[33];
  if (!issueSession(clientId, nowMs, token)) {
    return error(ApiStatus::ServerError);
  }
  ApiResponse response;
  const int written =
      std::snprintf(response.body, sizeof(response.body),
                    "{\"token\":\"%s\",\"expiresInMs\":%lu}", token,
                    static_cast<unsigned long>(sessionTimeoutMs_));
  response.length = written > 0 ? static_cast<size_t>(written) : 0u;
  return response;
}

ApiResponse ApiGateway::commandResponse(const ApiRequest& request) {
  if (findSession(request.sessionToken, request.clientId, request.nowMs) < 0) {
    return error(ApiStatus::Unauthorized);
  }
  if (request.bodyLength > ApiGateway::kMaxBodyLength || request.body == nullptr) {
    return error(ApiStatus::BadRequest);
  }

  Command command;
  char csrf[33];
  const bool parsed =
      parseCommandBody(request.body, request.bodyLength, command, csrf);
  if (!parsed) {
    return error(ApiStatus::BadRequest);
  }
  if (std::strcmp(csrf, request.sessionToken) != 0) {
    return error(ApiStatus::Forbidden);
  }
  if (command.id == 0) {
    return error(ApiStatus::BadRequest);
  }

  rover_.setHeartbeat(request.nowMs);
  const CommandResult result = rover_.submitCommand(command, request.nowMs);
  ApiResponse response;
  const bool accepted = result == CommandResult::Accepted;
  const int written = std::snprintf(
      response.body, sizeof(response.body),
      "{\"accepted\":%s,\"result\":\"%s\",\"rejected\":%s}",
      boolJson(accepted),
      accepted ? "accepted"
               : (result == CommandResult::Rejected ? "rejected" : "blocked"),
      boolJson(rover_.telemetry().lastCommandRejected));
  response.length = written > 0 ? static_cast<size_t>(written) : 0u;
  return response;
}

ApiResponse ApiGateway::heartbeatResponse(const ApiRequest& request) {
  if (findSession(request.sessionToken, request.clientId, request.nowMs) < 0) {
    return error(ApiStatus::Unauthorized);
  }
  Command ignored;
  char csrf[33];
  if (!parseCommandBody(request.body, request.bodyLength, ignored, csrf) ||
      std::strcmp(csrf, request.sessionToken) != 0) {
    return error(ApiStatus::BadRequest);
  }
  rover_.setHeartbeat(request.nowMs);
  ApiResponse response;
  const int written = std::snprintf(response.body, sizeof(response.body),
                                    "{\"heartbeat\":true}");
  response.length = written > 0 ? static_cast<size_t>(written) : 0u;
  return response;
}

ApiResponse ApiGateway::handle(const ApiRequest& request) {
  if (!rateAllowed(request.clientId, request.nowMs)) {
    return error(ApiStatus::TooManyRequests);
  }

  if (request.method == HttpMethod::Get &&
      std::strcmp(request.path, "/api/health") == 0) {
    ApiResponse response;
    const int written = std::snprintf(response.body, sizeof(response.body),
                                      "{\"status\":\"ok\"}");
    response.length = written > 0 ? static_cast<size_t>(written) : 0u;
    return response;
  }
  if (request.method == HttpMethod::Get &&
      std::strcmp(request.path, "/api/state") == 0) {
    return stateResponse();
  }
  if (request.method == HttpMethod::Post &&
      std::strcmp(request.path, "/api/session") == 0) {
    return sessionResponse(request.clientId, request.nowMs);
  }
  if (request.method == HttpMethod::Post &&
      std::strcmp(request.path, "/api/command") == 0) {
    return commandResponse(request);
  }
  if (request.method == HttpMethod::Post &&
      std::strcmp(request.path, "/api/heartbeat") == 0) {
    return heartbeatResponse(request);
  }
  return error(ApiStatus::NotFound);
}

}  // namespace agrirover
