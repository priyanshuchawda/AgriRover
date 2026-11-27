#pragma once

#include <cstddef>
#include <cstdint>

namespace agrirover {
namespace modbus {

// All constants below are derived from the Modbus RTU application protocol,
// not from any particular sensor, wiring layout or board. Slave IDs, register
// addresses, register counts and scaling remain caller-supplied inputs: this
// module neither knows nor guesses NPK hardware details.
inline constexpr uint8_t kReadHoldingRegisters = 0x03;
inline constexpr uint8_t kReadInputRegisters = 0x04;
inline constexpr uint8_t kExceptionFlag = 0x80;

inline constexpr size_t kReadRequestLength = 8;       // addr, fn, start, count, CRC16
inline constexpr size_t kExceptionResponseLength = 5; // addr, fn|0x80, code, CRC16
inline constexpr size_t kMaxRegisters = 64;           // bounded protocol limit
inline constexpr size_t kMaxRegisterBytes = kMaxRegisters * 2;
inline constexpr size_t kMaxReadResponseLength =
    kExceptionResponseLength + kMaxRegisterBytes; // 133 bytes

// Standard Modbus RTU CRC16 (polynomial 0xA001, initial value 0xFFFF).
// The CRC is transmitted little-endian (low byte first). This is protocol
// derived and independent of any physical layer or device implementation.
uint16_t crc16(const uint8_t* data, size_t length);

// Returns true only for frames of at least two bytes whose trailing
// little-endian CRC16 matches the preceding bytes.
bool crcValid(const uint8_t* frame, size_t length);

// Builds Function 03/04 requests into a caller-owned buffer. Rejects null
// output, unsupported functions, zero/oversized counts, address overflow and
// insufficient capacity. `outLength` is zeroed on failure.
bool buildReadRequest(uint8_t slave, uint8_t function, uint16_t start,
                      uint16_t count, uint8_t* out, size_t capacity,
                      size_t& outLength);

enum class ModbusStatus : uint8_t {
  Ok = 0,
  Exception,        // valid exception response; code returned by the overload
  InvalidArgument,  // null buffer, unsupported function, zero capacity
  InvalidSlave,
  InvalidFunction,
  InvalidLength,    // truncated, extra bytes, or frame larger than the bound
  InvalidByteCount, // zero, odd, or larger than the bounded register limit
  CrcMismatch,
  CapacityTooSmall  // response valid, but caller's register buffer is smaller
};

// Strict parser for Function 03/04 responses and their exception responses.
// Registers are decoded big-endian. `registerCount` is zeroed on every
// non-Ok/non-Exception result; no registers are written on failure.
ModbusStatus parseReadResponse(const uint8_t* frame, size_t length,
                               uint8_t expectedSlave, uint8_t expectedFunction,
                               uint16_t* registers, size_t capacity,
                               size_t& registerCount);

// Same checks, and also reports the one-byte Modbus exception code when the
// status is ModbusStatus::Exception. `exceptionCode` is zeroed otherwise.
ModbusStatus parseReadResponse(const uint8_t* frame, size_t length,
                               uint8_t expectedSlave, uint8_t expectedFunction,
                               uint16_t* registers, size_t capacity,
                               size_t& registerCount, uint8_t& exceptionCode);

enum class AccumulatorState : uint8_t {
  Incomplete = 0,
  Complete,
  Invalid, // framing/CRC violation; reset automatically before the next byte
  Error    // frame would exceed the fixed capacity; same recovery behaviour
};

// Non-blocking, byte-at-a-time RTU frame accumulator. It infers frame length
// from Function 03/04 headers (including 0x80 exception responses), so it needs
// no silence timers and performs no waits, allocation or copying beyond its
// fixed buffer. After a terminal state, the next push() starts a fresh frame;
// timeoutReset() discards a stalled partial frame.
class RtuFrameAccumulator {
 public:
  static constexpr size_t kCapacity = kMaxReadResponseLength;

  AccumulatorState push(uint8_t byte);
  void reset();
  void timeoutReset();

  const uint8_t* frame() const { return buffer_; }
  size_t length() const { return length_; }
  AccumulatorState state() const { return state_; }
  size_t expectedLength() const { return expectedLength_; }

 private:
  uint8_t buffer_[kCapacity] = {};
  size_t length_ = 0;
  size_t expectedLength_ = 0;
  AccumulatorState state_ = AccumulatorState::Incomplete;
};

}  // namespace modbus
}  // namespace agrirover
