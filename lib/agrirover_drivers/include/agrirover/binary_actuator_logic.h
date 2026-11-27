#pragma once

#include <cstdint>

namespace agrirover {
namespace drivers {

struct PumpConfig {
  // Explicit configuration flag; defaults to unconfigured.
  bool configured = false;

  bool valid() const noexcept { return configured; }
};

struct BuzzerConfig {
  bool configured = false;

  bool valid() const noexcept { return configured; }
};

class PumpLogic {
 public:
  explicit PumpLogic(const PumpConfig& config) noexcept
      : configured_(config.valid()) {}

  bool configured() const noexcept { return configured_; }
  bool update(bool requested) noexcept;
  bool command(bool requested) noexcept { return update(requested); }
  bool commanded() const noexcept { return commanded_; }
  void reset() noexcept { commanded_ = false; }

 private:
  bool configured_ = false;
  bool commanded_ = false;
};

class BuzzerLogic {
 public:
  explicit BuzzerLogic(const BuzzerConfig& config) noexcept
      : configured_(config.valid()) {}

  bool configured() const noexcept { return configured_; }
  bool update(bool requested) noexcept;
  bool command(bool requested) noexcept { return update(requested); }
  bool commanded() const noexcept { return commanded_; }
  void reset() noexcept { commanded_ = false; }

 private:
  bool configured_ = false;
  bool commanded_ = false;
};

}  // namespace drivers
}  // namespace agrirover
