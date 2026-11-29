#include <Arduino.h>

#include <cstring>

#include "agrirover/api.h"
#include "agrirover/config.h"
#include "agrirover/device.h"
#include "agrirover/rover.h"
#include "esp/embedded_server.h"
#include "esp/blynk_control.h"
#include "esp/esp_network.h"
#include "esp/esp_persistence.h"
#include "esp/history_source.h"
#include "safe_stubs.h"

#if __has_include("secrets.h")
#include "secrets.h"
#endif

using namespace agrirover;

class EspWatchdog : public IWatchdog {
 public:
  void kick() override { ESP.wdtFeed(); }
};

// Zeroed configuration, disabled commissioning and null adapters are
// deliberate. Networking and telemetry are live, but no physical actuator
// output is enabled until verified hardware data exists.
static Config kConfig{};
static NullSensors sensors;
static NullMotorDriver motors;
static NullPump pump;
static NullProbeServo probe;
static NullBuzzer buzzer;
static EspWatchdog watchdog;
static NullCommissioning commissioning;
static Rover rover(kConfig, sensors, motors, pump, probe, buzzer, watchdog,
                   commissioning);
static uint32_t commandSequence = 0u;

static DeviceAuth auth;
static DeviceCalibration calibration;
static EspPersistence persistence;
static EspNetwork network(auth, rover);
static BlynkControl blynkControl(rover, commandSequence);
static ApiGateway gateway(rover);
static EspHistorySource history(auth);
static EmbeddedServer server(rover, gateway, auth, calibration, persistence,
                             network, &history, commandSequence);

void setup() {
  Serial.begin(115200);
  persistence.begin();
  persistence.loadOrCreateAuth(auth);
#if defined(AGRIROVER_WIFI_SSID) && defined(AGRIROVER_WIFI_PASSWORD)
  if ((!auth.hasWifiCredentials() ||
       std::strcmp(auth.wifiSsid(), AGRIROVER_WIFI_SSID) != 0 ||
       std::strcmp(auth.wifiPassword(), AGRIROVER_WIFI_PASSWORD) != 0) &&
      auth.setWifiCredentials(AGRIROVER_WIFI_SSID,
                              AGRIROVER_WIFI_PASSWORD)) {
    persistence.saveAuth(auth);
  }
#endif
  persistence.loadCalibration(calibration);
  history.begin();
  network.begin(millis());
  blynkControl.begin();
  server.begin();
  rover.begin(millis());
}

void loop() {
  const uint32_t now = millis();
  network.loop(now);
  blynkControl.loop(now);
  rover.update(now);
  history.observe(rover.telemetry(), now);
  server.handleClient();
  // Software supervision checks the previous kick before feeding again.
  rover.kick(now);
  delay(5);  // yield to the ESP8266 Wi-Fi stack; no blocking sensor waits
}
