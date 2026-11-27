#include "agrirover/drivers.h"

#include <cmath>

namespace agrirover {
namespace drivers {
namespace {

bool finite(float value) noexcept { return std::isfinite(value); }

bool finitePositive(float value) noexcept {
  return finite(value) && value > 0.0f;
}

bool finiteNonNegative(float value) noexcept {
  return finite(value) && value >= 0.0f;
}

// Unsigned subtraction is intentionally wrap-safe for monotonic millisecond
// and microsecond counters.
uint32_t elapsedSince(uint32_t start, uint32_t now) noexcept {
  return now - start;
}

double minDouble(double lhs, double rhs) noexcept {
  return lhs < rhs ? lhs : rhs;
}

double maxDouble(double lhs, double rhs) noexcept {
  return lhs > rhs ? lhs : rhs;
}

void setForward(HBridgeDriveState& state, uint8_t pwm) noexcept {
  state.enable = true;
  state.in1 = true;
  state.in2 = false;
  state.pwm = pwm;
}

void setReverse(HBridgeDriveState& state, uint8_t pwm) noexcept {
  state.enable = true;
  state.in1 = false;
  state.in2 = true;
  state.pwm = pwm;
}

void writeLineTo(char* destination, std::size_t capacity,
                 const char* source) noexcept {
  if (destination == nullptr || capacity == 0u) {
    return;
  }

  std::size_t written = 0u;
  if (source != nullptr) {
    while (written + 1u < capacity && source[written] != '\0') {
      destination[written] = source[written];
      ++written;
    }
  }
  destination[written] = '\0';
}

}  // namespace

bool L298NPinConfig::valid() const noexcept {
  return leftEnable != kUndefinedPin && leftIn1 != kUndefinedPin &&
         leftIn2 != kUndefinedPin && rightEnable != kUndefinedPin &&
         rightIn1 != kUndefinedPin && rightIn2 != kUndefinedPin;
}

bool MotorDriveState::allOff() const noexcept {
  return left == HBridgeDriveState{} && right == HBridgeDriveState{};
}

bool L298NLogic::configured() const noexcept { return config_.valid(); }

MotorDriveState L298NLogic::map(Movement movement, uint8_t pwm) const noexcept {
  MotorDriveState result = allOff();

  if (!config_.valid() || pwm == 0u) {
    return result;
  }

  switch (movement) {
    case Movement::Stopped:
      return result;
    case Movement::Forward:
      setForward(result.left, pwm);
      setForward(result.right, pwm);
      break;
    case Movement::Reverse:
      setReverse(result.left, pwm);
      setReverse(result.right, pwm);
      break;
    case Movement::Left:
      setReverse(result.left, pwm);
      setForward(result.right, pwm);
      break;
    case Movement::Right:
      setForward(result.left, pwm);
      setReverse(result.right, pwm);
      break;
    default:
      return allOff();
  }

  return result;
}

MotorDriveState L298NLogic::allOff() noexcept { return MotorDriveState{}; }

bool UltrasonicConfig::valid() const noexcept {
  return timeoutUs != 0u && finitePositive(cmPerUs) &&
         finiteNonNegative(minDistanceCm) && finite(maxDistanceCm) &&
         maxDistanceCm > minDistanceCm;
}

UltrasonicAcquisition::UltrasonicAcquisition(
    const UltrasonicConfig& config) noexcept
    : config_(config),
      state_(config.valid() ? UltrasonicState::Idle
                            : UltrasonicState::Unconfigured) {}

bool UltrasonicAcquisition::configured() const noexcept {
  return config_.valid();
}

bool UltrasonicAcquisition::start(uint32_t nowUs, uint32_t nowMs) noexcept {
  lastUpdateMs_ = nowMs;
  reading_ = UltrasonicReading{};

  if (!config_.valid()) {
    state_ = UltrasonicState::Unconfigured;
    return false;
  }

  startedUs_ = nowUs;
  state_ = UltrasonicState::AwaitingPulse;
  return true;
}

bool UltrasonicAcquisition::submitPulseDuration(uint32_t pulseDurationUs,
                                                uint32_t timestampMs,
                                                uint32_t nowUs,
                                                uint32_t nowMs) noexcept {
  lastUpdateMs_ = nowMs;

  if (!config_.valid()) {
    state_ = UltrasonicState::Unconfigured;
    reading_ = UltrasonicReading{};
    return false;
  }

  if (state_ != UltrasonicState::AwaitingPulse) {
    return false;
  }

  const uint32_t ageUs = elapsedSince(startedUs_, nowUs);
  if (ageUs > config_.timeoutUs) {
    state_ = UltrasonicState::TimedOut;
    reading_ = UltrasonicReading{};
    return false;
  }

  if (pulseDurationUs == 0u || pulseDurationUs > ageUs) {
    state_ = UltrasonicState::InvalidData;
    reading_ = UltrasonicReading{};
    return false;
  }

  const double distance = static_cast<double>(pulseDurationUs) *
                          static_cast<double>(config_.cmPerUs) / 2.0;
  if (!std::isfinite(distance) ||
      distance < static_cast<double>(config_.minDistanceCm) ||
      distance > static_cast<double>(config_.maxDistanceCm)) {
    state_ = UltrasonicState::InvalidData;
    reading_ = UltrasonicReading{};
    return false;
  }

  reading_.valid = true;
  reading_.distanceCm = static_cast<float>(distance);
  reading_.pulseDurationUs = pulseDurationUs;
  reading_.timestampMs = timestampMs;
  state_ = UltrasonicState::Ready;
  return true;
}

UltrasonicReading UltrasonicAcquisition::update(uint32_t nowUs,
                                                 uint32_t nowMs) noexcept {
  lastUpdateMs_ = nowMs;

  if (!config_.valid()) {
    state_ = UltrasonicState::Unconfigured;
    reading_ = UltrasonicReading{};
    return reading_;
  }

  if (state_ == UltrasonicState::AwaitingPulse &&
      elapsedSince(startedUs_, nowUs) > config_.timeoutUs) {
    state_ = UltrasonicState::TimedOut;
    reading_ = UltrasonicReading{};
  }

  return reading_;
}

void UltrasonicAcquisition::reset() noexcept {
  reading_ = UltrasonicReading{};
  startedUs_ = 0u;
  lastUpdateMs_ = 0u;
  state_ = config_.valid() ? UltrasonicState::Idle
                           : UltrasonicState::Unconfigured;
}

bool ServoPulseConfig::valid() const noexcept {
  if (minPulseUs == 0u || maxPulseUs <= minPulseUs) {
    return false;
  }
  if (retractedPulseUs < minPulseUs || retractedPulseUs > maxPulseUs ||
      deployedPulseUs < minPulseUs || deployedPulseUs > maxPulseUs) {
    return false;
  }
  return true;
}

ServoLogic::ServoLogic(const ServoPulseConfig& config) noexcept
    : config_(config) {}

bool ServoLogic::configured() const noexcept { return config_.valid(); }

bool ServoLogic::request(ServoPosition position) noexcept {
  command_ = ServoCommand{};

  if (!config_.valid() || position == ServoPosition::Unknown) {
    return false;
  }

  const uint16_t pulse = position == ServoPosition::Deployed
                             ? config_.deployedPulseUs
                             : config_.retractedPulseUs;
  if (pulse < config_.minPulseUs || pulse > config_.maxPulseUs) {
    return false;
  }

  command_.requested = position;
  command_.positionKnown = true;
  command_.hasPulse = true;
  command_.pulseUs = pulse;
  return true;
}

void ServoLogic::reset() noexcept { command_ = ServoCommand{}; }

bool PumpLogic::update(bool requested) noexcept {
  commanded_ = configured_ && requested;
  return commanded_;
}

bool BuzzerLogic::update(bool requested) noexcept {
  commanded_ = configured_ && requested;
  return commanded_;
}

bool BatteryConfig::valid() const noexcept {
  return finitePositive(referenceVoltageV) && finitePositive(adcMax) &&
         finitePositive(dividerRatio) && finiteNonNegative(minVoltageV) &&
         finite(maxVoltageV) && maxVoltageV > minVoltageV &&
         finiteNonNegative(lowVoltageThresholdV);
}

bool BatteryMonitor::configured() const noexcept { return config_.valid(); }

BatteryReading BatteryMonitor::sample(uint32_t rawAdc,
                                      uint32_t timestampMs) const noexcept {
  BatteryReading result{};

  if (!config_.valid()) {
    return result;
  }

  const double raw = static_cast<double>(rawAdc);
  const double adcMaximum = static_cast<double>(config_.adcMax);
  if (raw > adcMaximum) {
    return result;
  }

  const double voltage = raw / adcMaximum *
                         static_cast<double>(config_.referenceVoltageV) *
                         static_cast<double>(config_.dividerRatio);
  if (!std::isfinite(voltage) ||
      voltage < static_cast<double>(config_.minVoltageV) ||
      voltage > static_cast<double>(config_.maxVoltageV)) {
    return result;
  }

  result.valid = true;
  result.voltageV = static_cast<float>(voltage);
  result.low = voltage <= static_cast<double>(config_.lowVoltageThresholdV);
  result.rawAdc = rawAdc;
  result.timestampMs = timestampMs;
  return result;
}

bool MoistureCalibration::valid() const noexcept {
  if (!finitePositive(static_cast<float>(adcMax))) {
    return false;
  }
  if (static_cast<double>(pointA.raw) > static_cast<double>(adcMax) ||
      static_cast<double>(pointB.raw) > static_cast<double>(adcMax)) {
    return false;
  }
  if (pointA.raw == pointB.raw) {
    return false;
  }
  return finite(pointA.percent) && finite(pointB.percent);
}

bool MoistureAcquisition::configured() const noexcept {
  return calibration_.valid();
}

MoistureReading MoistureAcquisition::sample(
    uint32_t rawAdc, uint32_t timestampMs) const noexcept {
  MoistureReading result{};

  if (!calibration_.valid() || rawAdc > calibration_.adcMax) {
    return result;
  }

  const uint32_t lowerRaw =
      calibration_.pointA.raw < calibration_.pointB.raw
          ? calibration_.pointA.raw
          : calibration_.pointB.raw;
  const uint32_t upperRaw =
      calibration_.pointA.raw < calibration_.pointB.raw
          ? calibration_.pointB.raw
          : calibration_.pointA.raw;
  if (rawAdc < lowerRaw || rawAdc > upperRaw) {
    return result;
  }

  const bool ascending = calibration_.pointA.raw < calibration_.pointB.raw;
  const double lowerPercent =
      static_cast<double>(ascending ? calibration_.pointA.percent
                                    : calibration_.pointB.percent);
  const double upperPercent =
      static_cast<double>(ascending ? calibration_.pointB.percent
                                    : calibration_.pointA.percent);
  const double fraction =
      static_cast<double>(rawAdc - lowerRaw) /
      static_cast<double>(upperRaw - lowerRaw);
  const double percent =
      lowerPercent + fraction * (upperPercent - lowerPercent);
  const double boundedLower = minDouble(lowerPercent, upperPercent);
  const double boundedUpper = maxDouble(lowerPercent, upperPercent);

  if (!std::isfinite(percent) || percent < boundedLower ||
      percent > boundedUpper) {
    return result;
  }

  result.valid = true;
  result.percent = static_cast<float>(percent);
  result.rawAdc = rawAdc;
  result.timestampMs = timestampMs;
  return result;
}

void OledLayout::render(const Telemetry& telemetry, Frame& frame) noexcept {
  for (std::size_t line = 0u; line < kLines; ++line) {
    for (std::size_t column = 0u; column < kBufferColumns; ++column) {
      frame[line][column] = '\0';
    }
    writeLineTo(frame[line].data(), kBufferColumns, telemetry.lines[line]);
  }
}

void OledLayout::render(const Telemetry& telemetry,
                        char (&buffer)[kLines][kBufferColumns]) noexcept {
  for (std::size_t line = 0u; line < kLines; ++line) {
    writeLineTo(buffer[line], kBufferColumns, telemetry.lines[line]);
  }
}

void OledLayout::writeLine(char (&destination)[kBufferColumns],
                           const char* source) noexcept {
  writeLineTo(destination, kBufferColumns, source);
}

DriverCommissioning DriverCommissioning::from(
    const L298NPinConfig& motorConfig,
    const UltrasonicConfig& ultrasonicConfig,
    const ServoPulseConfig& servoConfig, const PumpConfig& pumpConfig,
    const BuzzerConfig& buzzerConfig, const BatteryConfig& batteryConfig,
    const MoistureCalibration& moistureConfig) noexcept {
  DriverCommissioning result;
  result.motorDriverReady = motorConfig.valid();
  result.ultrasonicReady = ultrasonicConfig.valid();
  result.servoReady = servoConfig.valid();
  result.pumpReady = pumpConfig.valid();
  result.buzzerReady = buzzerConfig.valid();
  result.batteryReady = batteryConfig.valid();
  result.moistureReady = moistureConfig.valid();
  return result;
}

bool DriverCommissioning::allReady() const noexcept {
  return motorDriverReady && ultrasonicReady && servoReady && pumpReady &&
         buzzerReady && batteryReady && moistureReady;
}

bool DriverCommissioning::anyReady() const noexcept {
  return motorDriverReady || ultrasonicReady || servoReady || pumpReady ||
         buzzerReady || batteryReady || moistureReady;
}

}  // namespace drivers
}  // namespace agrirover
