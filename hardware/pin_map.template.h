#pragma once

#include <cstdint>

// PLACEHOLDER ONLY — DO NOT USE FOR WIRING OR FIRMWARE.
// Every value is undefined until the owner supplies the board revision,
// datasheets and verified electrical design. Never invent a pin number.

namespace agrirover {
namespace hardware {

constexpr uint8_t kPinUndefined = 0xFF;

struct PinMap {
  uint8_t motorLeftEnable = kPinUndefined;
  uint8_t motorLeftIn1 = kPinUndefined;
  uint8_t motorLeftIn2 = kPinUndefined;
  uint8_t motorRightEnable = kPinUndefined;
  uint8_t motorRightIn1 = kPinUndefined;
  uint8_t motorRightIn2 = kPinUndefined;
  uint8_t probeServoSignal = kPinUndefined;
  uint8_t secondaryServoSignal = kPinUndefined;
  uint8_t rs485Rx = kPinUndefined;
  uint8_t rs485Tx = kPinUndefined;
  uint8_t rs485Direction = kPinUndefined;
  uint8_t ultrasonicTrigger = kPinUndefined;
  uint8_t ultrasonicEcho = kPinUndefined;
  uint8_t i2cSda = kPinUndefined;
  uint8_t i2cScl = kPinUndefined;
  uint8_t moistureAdc = kPinUndefined;
  uint8_t batteryAdc = kPinUndefined;
  uint8_t pumpSwitch = kPinUndefined;
  uint8_t buzzer = kPinUndefined;
  uint8_t emergencyStopInput = kPinUndefined;
  uint8_t probeLimitSwitch = kPinUndefined;
};

constexpr PinMap kUnverifiedPinMap{};

}  // namespace hardware
}  // namespace agrirover
