#pragma once

#include <cstdint>

namespace agrirover {
namespace drivers {

enum class ServoPosition : uint8_t { Unknown = 0, Retracted, Deployed };

struct ServoPulseConfig {
  // Caller-supplied bounds and endpoint pulses. Zero means unconfigured.
  uint16_t minPulseUs = 0u;
  uint16_t maxPulseUs = 0u;
  uint16_t retractedPulseUs = 0u;
  uint16_t deployedPulseUs = 0u;

  bool valid() const noexcept;
};

struct ServoCommand {
  ServoPosition requested = ServoPosition::Unknown;
  bool positionKnown = false;
  bool hasPulse = false;
  uint16_t pulseUs = 0u;
};

// Stores a requested probe position and derives a bounded pulse. It never
// commands a pin or timer peripheral.
class ServoLogic {
 public:
  explicit ServoLogic(const ServoPulseConfig& config) noexcept;

  bool configured() const noexcept;
  bool request(ServoPosition position) noexcept;

  ServoCommand command() const noexcept { return command_; }
  bool positionKnown() const noexcept { return command_.positionKnown; }
  uint16_t pulseUs() const noexcept {
    return command_.hasPulse ? command_.pulseUs : 0u;
  }

  void reset() noexcept;

 private:
  ServoPulseConfig config_;
  ServoCommand command_{};
};

}  // namespace drivers
}  // namespace agrirover
