#pragma once

#include <cstdint>

// Owner-selected first-stage L298N direction pins. These constants document
// the proposed map only; firmware does not include this header or drive these
// pins. Verify the exact NodeMCU/L298N boards, jumper configuration and motor
// supply before connecting actuator power or enabling a hardware adapter.
namespace agrirover {
namespace hardware {
namespace proposed_motor_map {

constexpr uint8_t kIn1Gpio = 5;   // NodeMCU D1
constexpr uint8_t kIn2Gpio = 4;   // NodeMCU D2
constexpr uint8_t kIn3Gpio = 14;  // NodeMCU D5
constexpr uint8_t kIn4Gpio = 12;  // NodeMCU D6
constexpr uint8_t kUltrasonicTriggerGpio = 16;  // NodeMCU D0
constexpr uint8_t kUltrasonicEchoGpio = 13;     // NodeMCU D7

// ENA and ENB are proposed to remain enabled by board jumpers; they do not
// have ESP8266 GPIO assignments in this first-stage map.
// The ultrasonic model is only suspected to be HC-SR04. Owner handles supply
// and ECHO conditioning; firmware does not acquire sensor pulses yet.

}  // namespace proposed_motor_map
}  // namespace hardware
}  // namespace agrirover
