#include <Arduino.h>

#include "agrirover/config.h"
#include "agrirover/rover.h"
#include "safe_stubs.h"

using namespace agrirover;

class EspWatchdog : public IWatchdog {
 public:
  void kick() override { ESP.wdtFeed(); }
};

// Zeroed configuration and disabled commissioning are deliberate. Actuators
// stay OFF until a calibrated config and a verified hardware design exist.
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

void setup() {
  Serial.begin(115200);
  if (!rover.begin(millis())) {
    Serial.println(F("AgriRover: uncommissioned - actuators remain OFF"));
  }
}

void loop() {
  const uint32_t now = millis();
  // Software supervision checks the previous kick before feeding again.
  rover.update(now);
  rover.kick(now);
  delay(10);  // yields to the ESP8266 Wi-Fi/TCP/IP stack
}
