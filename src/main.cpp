#include <Arduino.h>

#include "agrirover/config.h"
#include "agrirover/rover.h"
#include "safe_stubs.h"

using namespace agrirover;

class EspWatchdog : public IWatchdog {
 public:
  void kick() override { ESP.wdtFeed(); }
};

// Zeroed configuration is invalid by design. Actuators stay OFF until a
// calibrated configuration is loaded from a verified source.
static Config kConfig{};
static NullSensors sensors;
static NullMotorDriver motors;
static NullPump pump;
static NullProbeServo probe;
static NullBuzzer buzzer;
static EspWatchdog watchdog;
static Rover rover(kConfig, sensors, motors, pump, probe, buzzer, watchdog);

void setup() {
  Serial.begin(115200);
  if (!rover.begin(millis())) {
    Serial.println(F("AgriRover: no verified config - actuators remain OFF"));
  }
}

void loop() {
  const uint32_t now = millis();
  rover.kick(now);
  rover.update(now);
  delay(10);  // yields to the ESP8266 Wi-Fi/TCP/IP stack; no blocking sensing
}
