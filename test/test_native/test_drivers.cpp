#include <unity.h>

#include <cstddef>

#include "agrirover/drivers.h"

using agrirover::Movement;
using namespace agrirover::drivers;

namespace {

// Opaque configuration tokens, not GPIO numbers or hardware specifications.
constexpr uint8_t kTokenA = 0xA1u;
constexpr uint8_t kTokenB = 0xA2u;
constexpr uint8_t kTokenC = 0xA3u;
constexpr uint8_t kTokenD = 0xA4u;
constexpr uint8_t kTokenE = 0xA5u;
constexpr uint8_t kTokenF = 0xA6u;

L298NPinConfig motorConfig() {
  L298NPinConfig config;
  config.leftEnable = kTokenA;
  config.leftIn1 = kTokenB;
  config.leftIn2 = kTokenC;
  config.rightEnable = kTokenD;
  config.rightIn1 = kTokenE;
  config.rightIn2 = kTokenF;
  return config;
}

UltrasonicConfig ultrasonicConfig() {
  UltrasonicConfig config;
  config.timeoutUs = 1000u;
  config.cmPerUs = 0.1f;
  config.minDistanceCm = 1.0f;
  config.maxDistanceCm = 10.0f;
  return config;
}

ServoPulseConfig servoConfig() {
  ServoPulseConfig config;
  config.minPulseUs = 1000u;
  config.maxPulseUs = 2000u;
  config.retractedPulseUs = 1100u;
  config.deployedPulseUs = 1900u;
  return config;
}

BatteryConfig batteryConfig() {
  BatteryConfig config;
  config.referenceVoltageV = 3.3f;
  config.adcMax = 1023.0f;
  config.dividerRatio = 2.0f;
  config.minVoltageV = 0.0f;
  config.maxVoltageV = 15.0f;
  config.lowVoltageThresholdV = 6.5f;
  return config;
}

MoistureCalibration moistureConfig() {
  MoistureCalibration calibration;
  calibration.adcMax = 1023u;
  calibration.pointA.raw = 0u;
  calibration.pointA.percent = 90.0f;
  calibration.pointB.raw = 1023u;
  calibration.pointB.percent = 10.0f;
  return calibration;
}

void expectOff(const MotorDriveState& state) {
  TEST_ASSERT_TRUE(state.allOff());
  TEST_ASSERT_FALSE(state.left.enable);
  TEST_ASSERT_FALSE(state.left.in1);
  TEST_ASSERT_FALSE(state.left.in2);
  TEST_ASSERT_EQUAL_INT(0, state.left.pwm);
  TEST_ASSERT_FALSE(state.right.enable);
  TEST_ASSERT_FALSE(state.right.in1);
  TEST_ASSERT_FALSE(state.right.in2);
  TEST_ASSERT_EQUAL_INT(0, state.right.pwm);
}

}  // namespace

void test_l298n_logic_maps_movements_and_refuses_unconfigured(void) {
  L298NLogic unconfigured(L298NPinConfig{});
  TEST_ASSERT_FALSE(unconfigured.configured());
  expectOff(unconfigured.map(Movement::Forward, 100u));

  L298NPinConfig partial = motorConfig();
  partial.rightIn2 = kUndefinedPin;
  L298NLogic partiallyConfigured(partial);
  TEST_ASSERT_FALSE(partiallyConfigured.configured());
  expectOff(partiallyConfigured.map(Movement::Reverse, 100u));

  L298NLogic logic(motorConfig());
  TEST_ASSERT_TRUE(logic.configured());

  expectOff(logic.map(Movement::Stopped, 100u));
  expectOff(logic.map(Movement::Forward, 0u));
  expectOff(logic.map(static_cast<Movement>(99), 100u));

  const HBridgeDriveState forward{true, true, false, 80u};
  const HBridgeDriveState reverse{true, false, true, 80u};

  MotorDriveState expected = L298NLogic::allOff();
  expected.left = forward;
  expected.right = forward;
  TEST_ASSERT_TRUE(expected == logic.map(Movement::Forward, 80u));

  expected.left = reverse;
  expected.right = reverse;
  TEST_ASSERT_TRUE(expected == logic.map(Movement::Reverse, 80u));

  expected.right = forward;
  TEST_ASSERT_TRUE(expected == logic.map(Movement::Left, 80u));

  expected.left = forward;
  expected.right = reverse;
  TEST_ASSERT_TRUE(expected == logic.map(Movement::Right, 80u));

  DriverCommissioning blank;
  TEST_ASSERT_FALSE(blank.motorDriverReady);
  TEST_ASSERT_FALSE(blank.ultrasonicReady);
  TEST_ASSERT_FALSE(blank.servoReady);
  TEST_ASSERT_FALSE(blank.pumpReady);
  TEST_ASSERT_FALSE(blank.buzzerReady);
  TEST_ASSERT_FALSE(blank.batteryReady);
  TEST_ASSERT_FALSE(blank.moistureReady);
  TEST_ASSERT_FALSE(blank.anyReady());
  TEST_ASSERT_FALSE(blank.allReady());

  const DriverCommissioning partialReady = DriverCommissioning::from(
      motorConfig(), UltrasonicConfig{}, ServoPulseConfig{}, PumpConfig{},
      BuzzerConfig{}, BatteryConfig{}, MoistureCalibration{});
  TEST_ASSERT_TRUE(partialReady.motorDriverReady);
  TEST_ASSERT_TRUE(partialReady.anyReady());
  TEST_ASSERT_FALSE(partialReady.allReady());
}

void test_ultrasonic_acquisition_is_nonblocking_and_validates(void) {
  UltrasonicAcquisition unconfigured(UltrasonicConfig{});
  TEST_ASSERT_FALSE(unconfigured.configured());
  TEST_ASSERT_EQUAL_INT(static_cast<int>(UltrasonicState::Unconfigured),
                        static_cast<int>(unconfigured.state()));
  TEST_ASSERT_FALSE(unconfigured.start(0u, 0u));
  TEST_ASSERT_FALSE(unconfigured.reading().valid);

  UltrasonicConfig badScale = ultrasonicConfig();
  badScale.cmPerUs = 0.0f;
  UltrasonicAcquisition invalidConfig(badScale);
  TEST_ASSERT_FALSE(invalidConfig.configured());
  TEST_ASSERT_FALSE(invalidConfig.start(0u, 0u));

  UltrasonicAcquisition sensor(ultrasonicConfig());
  TEST_ASSERT_TRUE(sensor.configured());
  TEST_ASSERT_EQUAL_INT(static_cast<int>(UltrasonicState::Idle),
                        static_cast<int>(sensor.state()));
  TEST_ASSERT_FALSE(sensor.reading().valid);

  TEST_ASSERT_TRUE(sensor.start(100u, 10u));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(UltrasonicState::AwaitingPulse),
                        static_cast<int>(sensor.state()));
  TEST_ASSERT_FALSE(sensor.update(200u, 11u).valid);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(UltrasonicState::AwaitingPulse),
                        static_cast<int>(sensor.state()));

  TEST_ASSERT_TRUE(sensor.submitPulseDuration(50u, 12u, 300u, 12u));
  const UltrasonicReading reading = sensor.reading();
  TEST_ASSERT_TRUE(reading.valid);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 2.5f, reading.distanceCm);
  TEST_ASSERT_EQUAL_UINT32(50u, reading.pulseDurationUs);
  TEST_ASSERT_EQUAL_UINT32(12u, reading.timestampMs);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(UltrasonicState::Ready),
                        static_cast<int>(sensor.state()));

  TEST_ASSERT_TRUE(sensor.start(1000u, 20u));
  TEST_ASSERT_FALSE(sensor.update(2001u, 21u).valid);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(UltrasonicState::TimedOut),
                        static_cast<int>(sensor.state()));
  TEST_ASSERT_FALSE(sensor.reading().valid);

  TEST_ASSERT_TRUE(sensor.start(3000u, 30u));
  TEST_ASSERT_FALSE(sensor.submitPulseDuration(500u, 31u, 3500u, 31u));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(UltrasonicState::InvalidData),
                        static_cast<int>(sensor.state()));
  TEST_ASSERT_FALSE(sensor.reading().valid);

  TEST_ASSERT_TRUE(sensor.start(4000u, 40u));
  TEST_ASSERT_FALSE(sensor.submitPulseDuration(0u, 40u, 4100u, 40u));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(UltrasonicState::InvalidData),
                        static_cast<int>(sensor.state()));
  TEST_ASSERT_FALSE(sensor.reading().valid);
}

void test_servo_pulse_bounds_and_unknown_position(void) {
  ServoLogic unconfigured(ServoPulseConfig{});
  TEST_ASSERT_FALSE(unconfigured.configured());
  TEST_ASSERT_FALSE(unconfigured.request(ServoPosition::Retracted));
  ServoCommand command = unconfigured.command();
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ServoPosition::Unknown),
                        static_cast<int>(command.requested));
  TEST_ASSERT_FALSE(command.positionKnown);
  TEST_ASSERT_FALSE(command.hasPulse);
  TEST_ASSERT_EQUAL_INT(0, command.pulseUs);

  ServoLogic servo(servoConfig());
  TEST_ASSERT_TRUE(servo.configured());
  TEST_ASSERT_TRUE(servo.request(ServoPosition::Deployed));
  command = servo.command();
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ServoPosition::Deployed),
                        static_cast<int>(command.requested));
  TEST_ASSERT_TRUE(command.positionKnown);
  TEST_ASSERT_TRUE(command.hasPulse);
  TEST_ASSERT_EQUAL_INT(1900, command.pulseUs);
  TEST_ASSERT_EQUAL_INT(1900, servo.pulseUs());

  TEST_ASSERT_TRUE(servo.request(ServoPosition::Retracted));
  TEST_ASSERT_EQUAL_INT(1100, servo.pulseUs());

  TEST_ASSERT_FALSE(servo.request(ServoPosition::Unknown));
  command = servo.command();
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ServoPosition::Unknown),
                        static_cast<int>(command.requested));
  TEST_ASSERT_FALSE(command.positionKnown);
  TEST_ASSERT_FALSE(command.hasPulse);
  TEST_ASSERT_EQUAL_INT(0, servo.pulseUs());

  ServoPulseConfig outOfRange = servoConfig();
  outOfRange.deployedPulseUs = 3000u;
  ServoLogic invalidServo(outOfRange);
  TEST_ASSERT_FALSE(invalidServo.configured());
  TEST_ASSERT_FALSE(invalidServo.request(ServoPosition::Deployed));
  TEST_ASSERT_FALSE(invalidServo.command().positionKnown);
  TEST_ASSERT_FALSE(invalidServo.command().hasPulse);
}

void test_battery_and_moisture_conversions_reject_bad_calibration(void) {
  BatteryMonitor unconfiguredBattery(BatteryConfig{});
  TEST_ASSERT_FALSE(unconfiguredBattery.configured());
  TEST_ASSERT_FALSE(unconfiguredBattery.sample(512u, 1u).valid);

  BatteryConfig zeroAdcMax = batteryConfig();
  zeroAdcMax.adcMax = 0.0f;
  BatteryMonitor badDivider(zeroAdcMax);
  TEST_ASSERT_FALSE(badDivider.configured());
  TEST_ASSERT_FALSE(badDivider.sample(512u, 1u).valid);

  BatteryMonitor battery(batteryConfig());
  TEST_ASSERT_TRUE(battery.configured());
  BatteryReading reading = battery.sample(512u, 7u);
  TEST_ASSERT_TRUE(reading.valid);
  TEST_ASSERT_TRUE(reading.low);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 3.3042f, reading.voltageV);
  TEST_ASSERT_EQUAL_UINT32(512u, reading.rawAdc);
  TEST_ASSERT_EQUAL_UINT32(7u, reading.timestampMs);

  reading = battery.sample(1023u, 8u);
  TEST_ASSERT_TRUE(reading.valid);
  TEST_ASSERT_FALSE(reading.low);
  TEST_ASSERT_FALSE(battery.sample(1024u, 9u).valid);

  MoistureAcquisition unconfiguredMoisture(MoistureCalibration{});
  TEST_ASSERT_FALSE(unconfiguredMoisture.configured());
  TEST_ASSERT_FALSE(unconfiguredMoisture.sample(512u, 1u).valid);

  MoistureCalibration zeroSpan = moistureConfig();
  zeroSpan.pointB.raw = zeroSpan.pointA.raw;
  MoistureAcquisition badCalibration(zeroSpan);
  TEST_ASSERT_FALSE(badCalibration.configured());
  TEST_ASSERT_FALSE(badCalibration.sample(512u, 1u).valid);

  MoistureAcquisition moisture(moistureConfig());
  TEST_ASSERT_TRUE(moisture.configured());
  MoistureReading moistureReading = moisture.sample(512u, 12u);
  TEST_ASSERT_TRUE(moistureReading.valid);
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 50.0f, moistureReading.percent);
  TEST_ASSERT_EQUAL_UINT32(512u, moistureReading.rawAdc);
  TEST_ASSERT_EQUAL_UINT32(12u, moistureReading.timestampMs);
  TEST_ASSERT_FALSE(moisture.sample(2000u, 13u).valid);
}

void test_oled_layout_is_bounded_and_safe(void) {
  OledLayout::Telemetry telemetry;
  telemetry.lines[0] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345";
  telemetry.lines[1] = nullptr;
  telemetry.lines[2] = "SHORT";
  telemetry.lines[3] = "";

  OledLayout::Frame frame{};
  OledLayout::render(telemetry, frame);
  TEST_ASSERT_EQUAL_UINT(4u, frame.size());
  TEST_ASSERT_EQUAL_UINT(22u, frame[0].size());
  TEST_ASSERT_EQUAL_STRING("ABCDEFGHIJKLMNOPQRSTU", frame[0].data());
  TEST_ASSERT_EQUAL_INT(0, frame[0][OledLayout::kColumns]);
  TEST_ASSERT_EQUAL_STRING("", frame[1].data());
  TEST_ASSERT_EQUAL_STRING("SHORT", frame[2].data());
  TEST_ASSERT_EQUAL_INT(0, frame[3][0]);

  char rawBuffer[OledLayout::kLines][OledLayout::kBufferColumns];
  for (std::size_t line = 0u; line < OledLayout::kLines; ++line) {
    for (std::size_t column = 0u; column < OledLayout::kBufferColumns;
         ++column) {
      rawBuffer[line][column] = 'X';
    }
  }

  OledLayout::render(telemetry, rawBuffer);
  TEST_ASSERT_EQUAL_STRING("ABCDEFGHIJKLMNOPQRSTU", rawBuffer[0]);
  TEST_ASSERT_EQUAL_INT(0, rawBuffer[0][OledLayout::kColumns]);
  TEST_ASSERT_EQUAL_INT(0, rawBuffer[1][0]);
  TEST_ASSERT_EQUAL_STRING("SHORT", rawBuffer[2]);
  TEST_ASSERT_EQUAL_INT(0, rawBuffer[3][0]);
}
