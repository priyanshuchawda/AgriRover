#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>

#include "agrirover/api.h"
#include "agrirover/config.h"
#include "agrirover/mock_hardware.h"
#include "agrirover/rover.h"

using namespace agrirover;

namespace {

// Simulation-only values. These are not hardware specifications.
Config simulationConfig() {
  Config config;
  config.moistureTargetPct = 35.0f;
  config.moistureHysteresisPct = 5.0f;
  config.irrigationNominalMs = 1000u;
  config.irrigationMaxMs = 2000u;
  config.irrigationCooldownMs = 3000u;
  config.irrigationBudgetMs = 4000u;
  config.obstacleStopCm = 25.0f;
  config.distancePlausibleMaxCm = 400.0f;
  config.lowBatteryV = 6.6f;
  config.batteryMaxV = 12.0f;
  config.sensorTimeoutMs = 1500u;
  config.watchdogTimeoutMs = 1500u;
  config.linkTimeoutMs = 1500u;
  config.maxMotorPwm = 128u;
  config.missionMaxMs = 120000u;
  config.missionMaxSamples = 8u;
  config.navigationStepMs = 1500u;
  config.settlingMs = 600u;
  config.sampleWaitMs = 800u;
  config.soakMs = 1000u;
  return config;
}

SensorSnapshot healthySensors(uint32_t timestampMs) {
  SensorSnapshot sensors;
  sensors.moisture.valid = true;
  sensors.moisture.value = 20.0f;
  sensors.moisture.timestampMs = timestampMs;
  sensors.temperature.valid = true;
  sensors.temperature.value = 27.4f;
  sensors.temperature.timestampMs = timestampMs;
  sensors.distance.valid = true;
  sensors.distance.value = 86.0f;
  sensors.distance.timestampMs = timestampMs;
  sensors.battery.valid = true;
  sensors.battery.value = 7.8f;
  sensors.battery.timestampMs = timestampMs;
  sensors.npk.valid = true;
  sensors.npk.nitrogen = 42;
  sensors.npk.phosphorus = 28;
  sensors.npk.potassium = 65;
  sensors.npk.timestampMs = timestampMs;
  return sensors;
}

bool toBool(const std::string& text) {
  return text == "1" || text == "true";
}

uint32_t toU32(const std::string& text) {
  return static_cast<uint32_t>(std::strtoul(text.c_str(), nullptr, 10));
}

std::string restOf(const std::string& line, size_t prefixLength) {
  if (line.size() <= prefixLength) {
    return "";
  }
  size_t start = prefixLength;
  while (start < line.size() && line[start] == ' ') {
    ++start;
  }
  return line.substr(start);
}

void assignChannel(SensorChannel& channel, const std::string& args,
                   uint32_t nowMs) {
  std::istringstream stream(args);
  std::string valid;
  std::string value;
  std::string timestamp;
  stream >> valid >> value >> timestamp;
  channel.valid = toBool(valid);
  channel.value = static_cast<float>(std::atof(value.c_str()));
  // A timestamp of 0 means "use the current simulated time". A non-zero
  // value lets the dashboard inject stale cached readings.
  channel.timestampMs = timestamp == "0" ? nowMs : toU32(timestamp);
}

std::string extractToken(const std::string& json) {
  const std::string key = "\"token\":\"";
  const size_t begin = json.find(key);
  if (begin == std::string::npos) {
    return "";
  }
  const size_t start = begin + key.size();
  const size_t end = json.find('"', start);
  if (end == std::string::npos) {
    return "";
  }
  return json.substr(start, end - start);
}

}  // namespace

int main() {
  Config config = simulationConfig();
  MockSensors sensors;
  MockMotorDriver motors;
  MockPump pump;
  MockProbeServo probe;
  MockBuzzer buzzer;
  MockWatchdog watchdog;
  MockCommissioning commissioning;
  Rover rover(config, sensors, motors, pump, probe, buzzer, watchdog,
              commissioning);
  ApiGateway api(rover);

  uint32_t nowMs = 0;
  sensors.next = healthySensors(nowMs);
  if (!rover.begin(nowMs)) {
    std::cout << "ERROR configuration rejected" << std::endl;
    return 1;
  }
  rover.setLinkConnected(true, nowMs);
  rover.setHeartbeat(nowMs);
  rover.kick(nowMs);
  rover.update(nowMs);
  std::cout << "READY" << std::endl;

  std::string token;
  std::string line;
  while (std::getline(std::cin, line)) {
    if (line.rfind("quit", 0) == 0) {
      break;
    }

    if (line.rfind("time ", 0) == 0) {
      nowMs = toU32(restOf(line, 4));
      rover.kick(nowMs);
      rover.update(nowMs);
      std::cout << "OK" << std::endl;
      continue;
    }
    if (line.rfind("link ", 0) == 0) {
      rover.setLinkConnected(toBool(restOf(line, 4)), nowMs);
      std::cout << "OK" << std::endl;
      continue;
    }
    if (line.rfind("sensor ", 0) == 0) {
      const std::string args = restOf(line, 6);
      const size_t firstSpace = args.find(' ');
      if (firstSpace == std::string::npos) {
        std::cout << "ERROR sensor" << std::endl;
        continue;
      }
      const std::string channel = args.substr(0, firstSpace);
      const std::string values = args.substr(firstSpace + 1);
      if (channel == "moisture") {
        assignChannel(sensors.next.moisture, values, nowMs);
      } else if (channel == "temperature") {
        assignChannel(sensors.next.temperature, values, nowMs);
      } else if (channel == "distance") {
        assignChannel(sensors.next.distance, values, nowMs);
      } else if (channel == "battery") {
        assignChannel(sensors.next.battery, values, nowMs);
      } else if (channel == "npk") {
        std::istringstream stream(values);
        std::string valid;
        std::string n;
        std::string p;
        std::string k;
        std::string timestamp;
        stream >> valid >> n >> p >> k >> timestamp;
        sensors.next.npk.valid = toBool(valid);
        sensors.next.npk.nitrogen = static_cast<uint16_t>(toU32(n));
        sensors.next.npk.phosphorus = static_cast<uint16_t>(toU32(p));
        sensors.next.npk.potassium = static_cast<uint16_t>(toU32(k));
        sensors.next.npk.timestampMs =
            timestamp == "0" ? nowMs : toU32(timestamp);
      } else {
        std::cout << "ERROR sensor" << std::endl;
        continue;
      }
      std::cout << "OK" << std::endl;
      continue;
    }
    if (line.rfind("fail ", 0) == 0) {
      const std::string args = restOf(line, 4);
      const size_t split = args.find(' ');
      const std::string target = args.substr(0, split);
      const bool enabled = toBool(args.substr(split + 1));
      if (target == "motor") {
        motors.forceFailure = enabled;
      } else if (target == "pump") {
        pump.forceFailure = enabled;
      } else if (target == "probe") {
        probe.forceFailure = enabled;
      } else if (target == "jam") {
        probe.jammed = enabled;
      } else if (target == "known") {
        probe.known = !enabled;
      } else {
        std::cout << "ERROR fail" << std::endl;
        continue;
      }
      std::cout << "OK" << std::endl;
      continue;
    }
    if (line == "session") {
      ApiRequest request;
      request.method = HttpMethod::Post;
      request.path = "/api/session";
      request.clientId = 1;
      request.nowMs = nowMs;
      const ApiResponse response = api.handle(request);
      token = extractToken(response.body);
      std::cout << "SESSION " << token << std::endl;
      continue;
    }

    ApiRequest request;
    request.clientId = 1;
    request.nowMs = nowMs;
    request.sessionToken = token.empty() ? nullptr : token.c_str();

    if (line.rfind("state", 0) == 0) {
      request.method = HttpMethod::Get;
      request.path = "/api/state";
      const ApiResponse response = api.handle(request);
      std::cout << "STATE " << response.body << std::endl;
      continue;
    }
    if (line.rfind("heartbeat", 0) == 0) {
      request.method = HttpMethod::Post;
      request.path = "/api/heartbeat";
      const std::string body = std::string("csrf=") + token;
      request.body = body.c_str();
      request.bodyLength = body.size();
      const ApiResponse response = api.handle(request);
      std::cout << "RESP " << static_cast<int>(response.status) << " "
                << response.body << std::endl;
      continue;
    }
    if (line.rfind("cmd ", 0) == 0) {
      request.method = HttpMethod::Post;
      request.path = "/api/command";
      const std::string body = restOf(line, 3);
      request.body = body.c_str();
      request.bodyLength = body.size();
      const ApiResponse response = api.handle(request);
      std::cout << "RESP " << static_cast<int>(response.status) << " "
                << response.body << std::endl;
      continue;
    }

    std::cout << "ERROR unknown" << std::endl;
  }

  return 0;
}
