#include "esp_network.h"

#include <Arduino.h>
#include <ESP8266WiFi.h>

#include <cstdio>
#include <cstring>

using namespace agrirover;

namespace {
constexpr uint32_t kStationAttemptMs = 10000u;
}

EspNetwork::EspNetwork(DeviceAuth& auth, Rover& rover)
    : auth_(auth), rover_(rover) {}

bool EspNetwork::begin(uint32_t nowMs) {
  const uint32_t chipId = static_cast<uint32_t>(ESP.getChipId());
  std::snprintf(apSsid_, sizeof(apSsid_), "AgriRover-%04X",
                static_cast<unsigned>(chipId & 0xFFFFu));

  WiFi.mode(WIFI_AP_STA);
  const bool apStarted = WiFi.softAP(apSsid_, auth_.setupKey());
  if (!apStarted) {
    return false;
  }

  Serial.println(F("AgriRover device: uncommissioned (actuators OFF)"));
  Serial.print(F("Provisioning AP: "));
  Serial.println(apSsid_);
  Serial.print(F("Setup key (also /api/session key): "));
  Serial.println(auth_.setupKey());

  stationConfigured_ = auth_.hasWifiCredentials();
  if (stationConfigured_) {
    attemptStation(nowMs);
  }
  applyLinkState(nowMs);
  return true;
}

void EspNetwork::attemptStation(uint32_t nowMs) {
  WiFi.disconnect();
  WiFi.begin(auth_.wifiSsid(), auth_.wifiPassword());
  nextAttemptMs_ = nowMs + kStationAttemptMs;
}

void EspNetwork::applyCredentials(uint32_t nowMs) {
  stationConfigured_ = auth_.hasWifiCredentials();
  if (stationConfigured_) {
    attemptStation(nowMs);
  } else {
    WiFi.disconnect();
    nextAttemptMs_ = 0;
  }
}

void EspNetwork::loop(uint32_t nowMs) {
  if (stationConfigured_ && WiFi.status() != WL_CONNECTED &&
      static_cast<uint32_t>(nowMs - nextAttemptMs_) < 0x80000000u) {
    attemptStation(nowMs);
  }
  applyLinkState(nowMs);
}

bool EspNetwork::stationConnected() {
  return WiFi.status() == WL_CONNECTED;
}

void EspNetwork::applyLinkState(uint32_t nowMs) {
  const bool connected =
      stationConnected() || WiFi.softAPgetStationNum() > 0u;
  if (connected != lastLink_) {
    lastLink_ = connected;
    rover_.setLinkConnected(connected, nowMs);
  }
}
