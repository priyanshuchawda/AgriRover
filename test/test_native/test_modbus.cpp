#include <cstddef>
#include <cstdint>

#include <unity.h>

#include "agrirover/modbus.h"

using namespace agrirover::modbus;

namespace {

// Local, independent CRC builder so frame fixtures do not depend on the
// function under test. The known-vector test below pins the expected bytes.
void appendTestCrc(uint8_t* frame, size_t dataLength) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < dataLength; ++i) {
    crc ^= frame[i];
    for (unsigned bit = 0; bit < 8u; ++bit) {
      crc = (crc & 1u) != 0u
                ? static_cast<uint16_t>((crc >> 1) ^ 0xA001u)
                : static_cast<uint16_t>(crc >> 1);
    }
  }
  frame[dataLength] = static_cast<uint8_t>(crc & 0xFFu);
  frame[dataLength + 1u] = static_cast<uint8_t>(crc >> 8);
}

// Protocol-specification-style read response: two arbitrary register values.
// The values are test data, not sensor calibration or hardware addresses.
void makeReadResponse(uint8_t* frame, uint8_t slave, uint8_t function,
                      uint8_t byteCount, const uint8_t* data) {
  frame[0] = slave;
  frame[1] = function;
  frame[2] = byteCount;
  for (size_t i = 0; i < byteCount; ++i) {
    frame[3u + i] = data[i];
  }
  appendTestCrc(frame, 3u + byteCount);
}

}  // namespace

void test_modbus_crc_matches_known_vector(void) {
  // Well-known Modbus RTU vector: 01 03 00 00 00 0A -> CRC C5 CD.
  const uint8_t request[6] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x0A};
  const uint16_t crc = crc16(request, sizeof(request));
  TEST_ASSERT_EQUAL_UINT16(0xCDC5u, crc);

  uint8_t framed[8] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x0A, 0xC5, 0xCD};
  TEST_ASSERT_TRUE(crcValid(framed, sizeof(framed)));
  TEST_ASSERT_FALSE(crcValid(framed, sizeof(framed) - 1u));
  TEST_ASSERT_FALSE(crcValid(nullptr, sizeof(framed)));
  TEST_ASSERT_FALSE(crcValid(framed, 1u));

  framed[6] ^= 0x01u;
  TEST_ASSERT_FALSE(crcValid(framed, sizeof(framed)));
}

void test_modbus_read_request_builder_is_bounded_and_strict(void) {
  uint8_t out[kReadRequestLength] = {};
  size_t length = 99u;

  TEST_ASSERT_TRUE(buildReadRequest(0x01u, kReadHoldingRegisters, 0x0000u,
                                    0x000Au, out, sizeof(out), length));
  TEST_ASSERT_EQUAL_UINT32(8u, static_cast<uint32_t>(length));
  const uint8_t expected[8] = {0x01, 0x03, 0x00, 0x00,
                               0x00, 0x0A, 0xC5, 0xCD};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, out, sizeof(expected));
  TEST_ASSERT_TRUE(crcValid(out, length));

  TEST_ASSERT_TRUE(buildReadRequest(0x01u, kReadInputRegisters, 0x0002u,
                                    0x0001u, out, sizeof(out), length));
  TEST_ASSERT_EQUAL_UINT8(0x04u, out[1]);
  TEST_ASSERT_EQUAL_UINT8(0x00u, out[2]);
  TEST_ASSERT_EQUAL_UINT8(0x02u, out[3]);
  TEST_ASSERT_EQUAL_UINT8(0x00u, out[4]);
  TEST_ASSERT_EQUAL_UINT8(0x01u, out[5]);
  TEST_ASSERT_TRUE(crcValid(out, length));

  // Every rejection must leave outLength at zero and never write past bounds.
  length = 99u;
  TEST_ASSERT_FALSE(buildReadRequest(0x01u, kReadHoldingRegisters, 0u, 1u,
                                     out, kReadRequestLength - 1u, length));
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(length));

  length = 99u;
  TEST_ASSERT_FALSE(buildReadRequest(0x01u, kReadHoldingRegisters, 0u, 0u,
                                     out, sizeof(out), length));
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(length));

  length = 99u;
  TEST_ASSERT_FALSE(buildReadRequest(0x01u, kReadHoldingRegisters, 0u,
                                     static_cast<uint16_t>(kMaxRegisters + 1u),
                                     out, sizeof(out), length));
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(length));

  length = 99u;
  TEST_ASSERT_FALSE(buildReadRequest(0x01u, 0x02u, 0u, 1u, out, sizeof(out),
                                     length));
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(length));

  length = 99u;
  TEST_ASSERT_FALSE(buildReadRequest(0x01u, kReadHoldingRegisters, 0xFFFFu, 2u,
                                     out, sizeof(out), length));
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(length));

  length = 99u;
  TEST_ASSERT_FALSE(buildReadRequest(0x01u, kReadHoldingRegisters, 0u, 1u,
                                     nullptr, sizeof(out), length));
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(length));
}

void test_modbus_read_response_rejects_malformed_frames(void) {
  const uint8_t data[4] = {0x00, 0x2A, 0x01, 0x00};
  uint8_t frame[16] = {};
  makeReadResponse(frame, 0x11u, kReadHoldingRegisters, 4u, data);

  uint16_t registers[4] = {};
  size_t count = 99u;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ModbusStatus::Ok),
                        static_cast<int>(parseReadResponse(
                            frame, 9u, 0x11u, kReadHoldingRegisters, registers,
                            4u, count)));
  TEST_ASSERT_EQUAL_UINT32(2u, static_cast<uint32_t>(count));
  TEST_ASSERT_EQUAL_UINT16(0x002Au, registers[0]);
  TEST_ASSERT_EQUAL_UINT16(0x0100u, registers[1]);

  count = 99u;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ModbusStatus::InvalidSlave),
                        static_cast<int>(parseReadResponse(
                            frame, 9u, 0x12u, kReadHoldingRegisters, registers,
                            4u, count)));
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(count));

  count = 99u;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ModbusStatus::InvalidFunction),
                        static_cast<int>(parseReadResponse(
                            frame, 9u, 0x11u, kReadInputRegisters, registers,
                            4u, count)));
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(count));

  // Odd byte count: recompute CRC so the byte-count check is what rejects it.
  uint8_t odd[16] = {};
  makeReadResponse(odd, 0x11u, kReadHoldingRegisters, 4u, data);
  odd[2] = 0x03u;
  appendTestCrc(odd, 6u);  // three data bytes, then CRC at offsets 6 and 7
  count = 99u;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ModbusStatus::InvalidByteCount),
                        static_cast<int>(parseReadResponse(
                            odd, 8u, 0x11u, kReadHoldingRegisters, registers,
                            4u, count)));
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(count));

  // Declared two bytes but four present: extra trailing bytes are rejected.
  uint8_t mismatch[16] = {};
  makeReadResponse(mismatch, 0x11u, kReadHoldingRegisters, 4u, data);
  mismatch[2] = 0x02u;
  appendTestCrc(mismatch, 7u);  // CRC covers all nine supplied bytes
  count = 99u;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ModbusStatus::InvalidLength),
                        static_cast<int>(parseReadResponse(
                            mismatch, 9u, 0x11u, kReadHoldingRegisters,
                            registers, 4u, count)));
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(count));

  // Truncated frame and frame with an extra byte after a valid CRC.
  count = 99u;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ModbusStatus::InvalidLength),
                        static_cast<int>(parseReadResponse(
                            frame, 8u, 0x11u, kReadHoldingRegisters, registers,
                            4u, count)));
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(count));

  uint8_t extra[17] = {};
  makeReadResponse(extra, 0x11u, kReadHoldingRegisters, 4u, data);
  extra[9] = 0x00u;
  count = 99u;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ModbusStatus::InvalidLength),
                        static_cast<int>(parseReadResponse(
                            extra, 10u, 0x11u, kReadHoldingRegisters, registers,
                            4u, count)));
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(count));

  // Caller capacity is strictly enforced and untouched on failure.
  registers[0] = 0xDEADu;
  count = 99u;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ModbusStatus::CapacityTooSmall),
                        static_cast<int>(parseReadResponse(
                            frame, 9u, 0x11u, kReadHoldingRegisters, registers,
                            1u, count)));
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(count));
  TEST_ASSERT_EQUAL_UINT16(0xDEADu, registers[0]);

  count = 99u;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ModbusStatus::InvalidArgument),
                        static_cast<int>(parseReadResponse(
                            frame, 9u, 0x11u, 0x06u, registers, 4u, count)));
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(count));

  count = 99u;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ModbusStatus::InvalidArgument),
                        static_cast<int>(parseReadResponse(
                            nullptr, 9u, 0x11u, kReadHoldingRegisters,
                            registers, 4u, count)));
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(count));
}

void test_modbus_exception_and_crc_failures_are_detected(void) {
  uint8_t exception[8] = {};
  exception[0] = 0x11u;
  exception[1] = static_cast<uint8_t>(kExceptionFlag | kReadHoldingRegisters);
  exception[2] = 0x02u;  // standard illegal-data-address exception code
  appendTestCrc(exception, 3u);

  uint16_t registers[4] = {};
  size_t count = 99u;
  uint8_t code = 0xFFu;
  TEST_ASSERT_EQUAL_INT(
      static_cast<int>(ModbusStatus::Exception),
      static_cast<int>(parseReadResponse(exception, 5u, 0x11u,
                                         kReadHoldingRegisters, registers, 4u,
                                         count, code)));
  TEST_ASSERT_EQUAL_UINT8(0x02u, code);
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(count));

  // Exception for a different function must not be accepted.
  count = 99u;
  code = 0xFFu;
  TEST_ASSERT_EQUAL_INT(
      static_cast<int>(ModbusStatus::InvalidFunction),
      static_cast<int>(parseReadResponse(exception, 5u, 0x11u,
                                         kReadInputRegisters, registers, 4u,
                                         count, code)));
  TEST_ASSERT_EQUAL_UINT8(0u, code);
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(count));

  // Exception frame with an extra byte is not a valid exception response.
  uint8_t longException[8] = {};
  longException[0] = 0x11u;
  longException[1] =
      static_cast<uint8_t>(kExceptionFlag | kReadHoldingRegisters);
  longException[2] = 0x02u;
  longException[3] = 0xAAu;
  appendTestCrc(longException, 4u);
  count = 99u;
  TEST_ASSERT_EQUAL_INT(
      static_cast<int>(ModbusStatus::InvalidLength),
      static_cast<int>(parseReadResponse(longException, 6u, 0x11u,
                                         kReadHoldingRegisters, registers, 4u,
                                         count, code)));
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(count));

  const uint8_t data[4] = {0x00, 0x2A, 0x01, 0x00};
  uint8_t frame[16] = {};
  makeReadResponse(frame, 0x11u, kReadHoldingRegisters, 4u, data);
  frame[7] ^= 0x01u;  // corrupt a data byte, invalidating the CRC
  count = 99u;
  TEST_ASSERT_FALSE(crcValid(frame, 9u));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ModbusStatus::CrcMismatch),
                        static_cast<int>(parseReadResponse(
                            frame, 9u, 0x11u, kReadHoldingRegisters, registers,
                            4u, count)));
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(count));

  count = 99u;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ModbusStatus::InvalidLength),
                        static_cast<int>(parseReadResponse(
                            frame, 0u, 0x11u, kReadHoldingRegisters, registers,
                            4u, count)));
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(count));
}

void test_modbus_accumulator_recovers_from_garbage_and_oversize(void) {
  const uint8_t data[4] = {0x00, 0x2A, 0x01, 0x00};
  uint8_t frame[16] = {};
  makeReadResponse(frame, 0x11u, kReadHoldingRegisters, 4u, data);

  RtuFrameAccumulator accumulator;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(AccumulatorState::Incomplete),
                        static_cast<int>(accumulator.state()));
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(accumulator.length()));

  // Garbage with an unsupported function is rejected immediately.
  TEST_ASSERT_EQUAL_INT(static_cast<int>(AccumulatorState::Incomplete),
                        static_cast<int>(accumulator.push(0xFFu)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(AccumulatorState::Invalid),
                        static_cast<int>(accumulator.push(0x99u)));

  // The next byte after a terminal state starts a fresh frame.
  for (size_t i = 0; i < 9u; ++i) {
    const AccumulatorState state = accumulator.push(frame[i]);
    if (i + 1u < 9u) {
      TEST_ASSERT_EQUAL_INT(static_cast<int>(AccumulatorState::Incomplete),
                            static_cast<int>(state));
    } else {
      TEST_ASSERT_EQUAL_INT(static_cast<int>(AccumulatorState::Complete),
                            static_cast<int>(state));
    }
  }
  TEST_ASSERT_EQUAL_UINT32(9u, static_cast<uint32_t>(accumulator.length()));
  TEST_ASSERT_EQUAL_UINT32(9u,
                           static_cast<uint32_t>(accumulator.expectedLength()));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(frame, accumulator.frame(), 9u);

  uint16_t registers[4] = {};
  size_t count = 99u;
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ModbusStatus::Ok),
                        static_cast<int>(parseReadResponse(
                            accumulator.frame(), accumulator.length(), 0x11u,
                            kReadHoldingRegisters, registers, 4u, count)));
  TEST_ASSERT_EQUAL_UINT32(2u, static_cast<uint32_t>(count));

  // A partial frame can be discarded explicitly on timeout.
  accumulator.timeoutReset();
  TEST_ASSERT_EQUAL_UINT32(0u, static_cast<uint32_t>(accumulator.length()));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(AccumulatorState::Incomplete),
                        static_cast<int>(accumulator.state()));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(AccumulatorState::Incomplete),
                        static_cast<int>(accumulator.push(frame[0])));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(AccumulatorState::Incomplete),
                        static_cast<int>(accumulator.push(frame[1])));
  accumulator.timeoutReset();

  // Oversized byte count is an Error and does not poison the next frame.
  TEST_ASSERT_EQUAL_INT(static_cast<int>(AccumulatorState::Incomplete),
                        static_cast<int>(accumulator.push(0x11u)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(AccumulatorState::Incomplete),
                        static_cast<int>(accumulator.push(0x03u)));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(AccumulatorState::Error),
                        static_cast<int>(accumulator.push(0x82u)));

  for (size_t i = 0; i < 9u; ++i) {
    const AccumulatorState state = accumulator.push(frame[i]);
    if (i + 1u < 9u) {
      TEST_ASSERT_EQUAL_INT(static_cast<int>(AccumulatorState::Incomplete),
                            static_cast<int>(state));
    } else {
      TEST_ASSERT_EQUAL_INT(static_cast<int>(AccumulatorState::Complete),
                            static_cast<int>(state));
    }
  }

  // Corrupted CRC is rejected and the accumulator is reusable afterwards.
  uint8_t badFrame[16] = {};
  makeReadResponse(badFrame, 0x11u, kReadHoldingRegisters, 4u, data);
  badFrame[7] ^= 0x01u;
  accumulator.reset();
  for (size_t i = 0; i < 9u; ++i) {
    const AccumulatorState state = accumulator.push(badFrame[i]);
    if (i + 1u < 9u) {
      TEST_ASSERT_EQUAL_INT(static_cast<int>(AccumulatorState::Incomplete),
                            static_cast<int>(state));
    } else {
      TEST_ASSERT_EQUAL_INT(static_cast<int>(AccumulatorState::Invalid),
                            static_cast<int>(state));
    }
  }

  accumulator.reset();
  for (size_t i = 0; i < 9u; ++i) {
    const AccumulatorState state = accumulator.push(frame[i]);
    if (i + 1u < 9u) {
      TEST_ASSERT_EQUAL_INT(static_cast<int>(AccumulatorState::Incomplete),
                            static_cast<int>(state));
    } else {
      TEST_ASSERT_EQUAL_INT(static_cast<int>(AccumulatorState::Complete),
                            static_cast<int>(state));
    }
  }
}
