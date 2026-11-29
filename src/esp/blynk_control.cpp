#include "blynk_control.h"

#include <ctime>
#include <cstring>

#if __has_include("secrets.h")
#include "secrets.h"
#endif

#ifndef BLYNK_TEMPLATE_ID
#define BLYNK_TEMPLATE_ID ""
#endif
#ifndef BLYNK_TEMPLATE_NAME
#define BLYNK_TEMPLATE_NAME "AgriRover"
#endif
#ifndef BLYNK_AUTH_TOKEN
#define BLYNK_AUTH_TOKEN ""
#endif

#define BLYNK_DEVICE_NAME BLYNK_TEMPLATE_NAME
#include <BlynkSimpleEsp8266_SSL.h>

using namespace agrirover;

namespace {
BlynkControl* gControl = nullptr;
constexpr uint32_t kReconnectIntervalMs = 10000u;
constexpr uint32_t kHeartbeatIntervalMs = 1000u;
}

BlynkControl::BlynkControl(Rover& rover, uint32_t& commandSequence)
    : rover_(rover), commandSequence_(commandSequence) {
  gControl = this;
}

bool BlynkControl::begin() {
  enabled_ = BLYNK_TEMPLATE_ID[0] != '\0' &&
             std::strcmp(BLYNK_TEMPLATE_ID, "YOUR_TEMPLATE_ID") != 0 &&
             BLYNK_AUTH_TOKEN[0] != '\0' &&
             std::strcmp(BLYNK_AUTH_TOKEN, "YOUR_DEVICE_AUTH_TOKEN") != 0;
  if (!enabled_) {
    Serial.println(F("Blynk disabled: configure include/secrets.h"));
    return false;
  }
  // Start NTP asynchronously. The TLS client verifies server certificates
  // against current time, so do not call connect() until the clock is ready.
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  Blynk.config(BLYNK_AUTH_TOKEN);
  Serial.println(F("Blynk Cloud configured; waiting for Wi-Fi"));
  return true;
}

void BlynkControl::loop(uint32_t nowMs) {
  if (!enabled_) {
    return;
  }

  if (Blynk.connected()) {
    Blynk.run();
  } else if (static_cast<uint32_t>(nowMs - nextConnectMs_) <
             0x80000000u) {
    nextConnectMs_ = nowMs + kReconnectIntervalMs;
    if (std::time(nullptr) >= 100000) {
      if (Blynk.connect(1000u)) {
        // Clear every momentary control so reconnection cannot resume motion.
        for (uint8_t pin = 0u; pin <= 5u; ++pin) {
          Blynk.virtualWrite(pin, 0);
        }
        movement_ = Movement::Stopped;
        pwm_ = 0;
      }
    }
  }

  const bool connected = Blynk.connected();
  if (connected) {
    if (!wasConnected_) {
      rover_.setLinkConnected(true, nowMs);
    }
    if (static_cast<uint32_t>(nowMs - lastHeartbeatMs_) >=
        kHeartbeatIntervalMs) {
      rover_.setHeartbeat(nowMs);
      lastHeartbeatMs_ = nowMs;
    }
  } else if (wasConnected_) {
    rover_.setLinkConnected(false, nowMs);
    movement_ = Movement::Stopped;
    pwm_ = 0;
  }
  wasConnected_ = connected;
}

void BlynkControl::submit(bool arm, bool disarm, bool emergencyStop,
                          bool releaseEstop) {
  if (!enabled_ || !Blynk.connected()) {
    return;
  }
  Command command;
  command.id = nextEspCommandId(commandSequence_);
  command.timestampMs = millis();
  command.mode = Mode::Manual;
  command.movement = movement_;
  command.pwm = pwm_;
  command.arm = arm;
  command.disarm = disarm;
  command.emergencyStop = emergencyStop;
  command.releaseEstop = releaseEstop;
  rover_.setHeartbeat(command.timestampMs);
  rover_.submitCommand(command, command.timestampMs);
}

void BlynkControl::setMovement(int value) {
  if (value < 0 || value > 4) {
    movement_ = Movement::Stopped;
    pwm_ = 0;
  } else {
    movement_ = static_cast<Movement>(value);
  }
  submit();
}

void BlynkControl::setPwm(int value) {
  if (value < 0 || value > 255) {
    movement_ = Movement::Stopped;
    pwm_ = 0;
  } else {
    pwm_ = static_cast<uint8_t>(value);
    if (pwm_ == 0u) {
      movement_ = Movement::Stopped;
    }
  }
  submit();
}

void BlynkControl::setArm(bool enabled) {
  submit(enabled, !enabled);
}

void BlynkControl::setEmergencyStop(bool enabled) {
  if (enabled) {
    submit(false, false, true);
  }
}

void BlynkControl::releaseEmergencyStop(bool enabled) {
  if (enabled) {
    submit(false, false, false, true);
  }
}

BLYNK_WRITE(V0) {  // explicit stop button
  if (gControl != nullptr) {
    if (param.asInt() == 1) {
      gControl->setMovement(0);
    }
  }
}

BLYNK_WRITE(V1) {  // forward, momentary
  if (gControl != nullptr) {
    gControl->setMovement(param.asInt() == 1 ? 1 : 0);
  }
}

BLYNK_WRITE(V2) {  // reverse, momentary
  if (gControl != nullptr) {
    gControl->setMovement(param.asInt() == 1 ? 2 : 0);
  }
}

BLYNK_WRITE(V3) {  // left, momentary
  if (gControl != nullptr) {
    gControl->setMovement(param.asInt() == 1 ? 3 : 0);
  }
}

BLYNK_WRITE(V4) {  // right, momentary
  if (gControl != nullptr) {
    gControl->setMovement(param.asInt() == 1 ? 4 : 0);
  }
}

BLYNK_WRITE(V5) {
  if (gControl != nullptr) {
    gControl->setPwm(param.asInt());
  }
}

BLYNK_WRITE(V6) {
  if (gControl != nullptr) {
    gControl->setArm(param.asInt() == 1);
  }
}

BLYNK_WRITE(V7) {
  if (gControl != nullptr) {
    gControl->setEmergencyStop(param.asInt() == 1);
  }
}

BLYNK_WRITE(V8) {
  if (gControl != nullptr) {
    gControl->releaseEmergencyStop(param.asInt() == 1);
  }
}
