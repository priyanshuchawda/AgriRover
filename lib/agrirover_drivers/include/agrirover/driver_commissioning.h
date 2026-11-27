#pragma once

#include "agrirover/battery_monitor.h"
#include "agrirover/binary_actuator_logic.h"
#include "agrirover/l298n_logic.h"
#include "agrirover/moisture_acquisition.h"
#include "agrirover/servo_logic.h"
#include "agrirover/ultrasonic_acquisition.h"

namespace agrirover {
namespace drivers {

// All flags default to false. This aggregate reports readiness only; it does
// not enable any output by itself.
struct DriverCommissioning {
  bool motorDriverReady = false;
  bool ultrasonicReady = false;
  bool servoReady = false;
  bool pumpReady = false;
  bool buzzerReady = false;
  bool batteryReady = false;
  bool moistureReady = false;

  static DriverCommissioning from(const L298NPinConfig& motorConfig,
                                  const UltrasonicConfig& ultrasonicConfig,
                                  const ServoPulseConfig& servoConfig,
                                  const PumpConfig& pumpConfig,
                                  const BuzzerConfig& buzzerConfig,
                                  const BatteryConfig& batteryConfig,
                                  const MoistureCalibration& moistureConfig) noexcept;

  bool allReady() const noexcept;
  bool anyReady() const noexcept;
};

}  // namespace drivers
}  // namespace agrirover
