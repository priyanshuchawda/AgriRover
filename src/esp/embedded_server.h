#pragma once

#include <ESP8266WebServer.h>

#include <cstdint>

#include "agrirover/api.h"
#include "agrirover/device.h"
#include "agrirover/rover.h"
#include "esp_network.h"
#include "esp_persistence.h"
#include "command_sequence.h"

// Embedded HTTP transport. It adapts the portable ApiGateway to
// ESP8266WebServer and serves the dashboard from LittleFS. It never exposes
// session tokens in JSON and never permits actuator control while the board is
// uncommissioned.
class EmbeddedServer {
 public:
  EmbeddedServer(agrirover::Rover& rover, agrirover::ApiGateway& gateway,
                 agrirover::DeviceAuth& auth,
                 agrirover::DeviceCalibration& calibration,
                 EspPersistence& persistence, EspNetwork& network,
                 agrirover::IHistorySource* history,
                 uint32_t& commandSequence);

  bool begin();
  void handleClient();

 private:
  void setSecurityHeaders();
  void sendJson(int status, const char* body);
  void sendError(int status, const char* code);
  bool originAllowed() const;
  bool requestedWithAllowed() const;
  bool sessionToken(char token[33]) const;
  bool authorized(char token[33]) const;
  bool readBody(char* out, size_t capacity, size_t& length);

  void handleRoot();
  void handleAsset(const char* path, const char* contentType);
  void handleHealth();
  void handleState();
  void handleSession();
  void handleCommand();
  void handleHeartbeat();
  void handleProvision();
  void handleTimeSync();
  void handleCalibration();
  void handleHistoryCsv();

  agrirover::Rover& rover_;
  agrirover::ApiGateway& gateway_;
  agrirover::DeviceAuth& auth_;
  agrirover::DeviceCalibration& calibration_;
  EspPersistence& persistence_;
  EspNetwork& network_;
  agrirover::IHistorySource* history_;
  ESP8266WebServer server_{80};
  uint32_t& commandSequence_;
};
