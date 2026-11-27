#include "agrirover/modbus.h"

namespace agrirover {
namespace modbus {
namespace {

bool isReadFunction(uint8_t function) {
  return function == kReadHoldingRegisters || function == kReadInputRegisters;
}

bool isReadExceptionFunction(uint8_t function) {
  return function == static_cast<uint8_t>(kExceptionFlag | kReadHoldingRegisters) ||
         function == static_cast<uint8_t>(kExceptionFlag | kReadInputRegisters);
}

ModbusStatus parseReadResponseImpl(const uint8_t* frame, size_t length,
                                   uint8_t expectedSlave,
                                   uint8_t expectedFunction,
                                   uint16_t* registers, size_t capacity,
                                   size_t& registerCount,
                                   uint8_t* exceptionCode) {
  registerCount = 0;
  if (exceptionCode != nullptr) {
    *exceptionCode = 0;
  }
  if (frame == nullptr || registers == nullptr || capacity == 0 ||
      !isReadFunction(expectedFunction)) {
    return ModbusStatus::InvalidArgument;
  }
  if (length < kExceptionResponseLength || length > kMaxReadResponseLength) {
    return ModbusStatus::InvalidLength;
  }

  // Structural checks use the declared byte count before CRC so truncated or
  // padded frames are reported as length errors rather than CRC errors.
  const uint8_t function = frame[1];
  size_t decodedCount = 0;
  if ((function & kExceptionFlag) != 0) {
    if (length != kExceptionResponseLength) {
      return ModbusStatus::InvalidLength;
    }
  } else if (function == expectedFunction) {
    const uint8_t byteCount = frame[2];
    if (byteCount == 0 || (byteCount & 1u) != 0 ||
        byteCount > kMaxRegisterBytes) {
      return ModbusStatus::InvalidByteCount;
    }
    if (length != kExceptionResponseLength + byteCount) {
      return ModbusStatus::InvalidLength;
    }
    decodedCount = byteCount / 2u;
  }

  if (!crcValid(frame, length)) {
    return ModbusStatus::CrcMismatch;
  }
  if (frame[0] != expectedSlave) {
    return ModbusStatus::InvalidSlave;
  }

  if ((function & kExceptionFlag) != 0) {
    if (function != static_cast<uint8_t>(kExceptionFlag | expectedFunction)) {
      return ModbusStatus::InvalidFunction;
    }
    if (exceptionCode != nullptr) {
      *exceptionCode = frame[2];
    }
    return ModbusStatus::Exception;
  }
  if (function != expectedFunction) {
    return ModbusStatus::InvalidFunction;
  }
  if (capacity < decodedCount) {
    return ModbusStatus::CapacityTooSmall;
  }

  for (size_t i = 0; i < decodedCount; ++i) {
    const size_t offset = 3u + (i * 2u);
    registers[i] = static_cast<uint16_t>(
        (static_cast<uint16_t>(frame[offset]) << 8) | frame[offset + 1u]);
  }
  registerCount = decodedCount;
  return ModbusStatus::Ok;
}

}  // namespace

uint16_t crc16(const uint8_t* data, size_t length) {
  if (data == nullptr) {
    return 0xFFFF;
  }
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < length; ++i) {
    crc ^= data[i];
    for (unsigned bit = 0; bit < 8u; ++bit) {
      if ((crc & 0x0001u) != 0) {
        crc = static_cast<uint16_t>((crc >> 1) ^ 0xA001u);
      } else {
        crc = static_cast<uint16_t>(crc >> 1);
      }
    }
  }
  return crc;
}

bool crcValid(const uint8_t* frame, size_t length) {
  if (frame == nullptr || length < 2u) {
    return false;
  }
  const uint16_t crc = crc16(frame, length - 2u);
  return frame[length - 2u] == static_cast<uint8_t>(crc & 0xFFu) &&
         frame[length - 1u] == static_cast<uint8_t>(crc >> 8);
}

bool buildReadRequest(uint8_t slave, uint8_t function, uint16_t start,
                      uint16_t count, uint8_t* out, size_t capacity,
                      size_t& outLength) {
  outLength = 0;
  if (out == nullptr || !isReadFunction(function) || count == 0 ||
      count > kMaxRegisters || capacity < kReadRequestLength) {
    return false;
  }
  // Protocol address space is 0x0000..0xFFFF; reject wrapped ranges.
  if (static_cast<uint32_t>(start) + static_cast<uint32_t>(count) > 0x10000u) {
    return false;
  }

  out[0] = slave;
  out[1] = function;
  out[2] = static_cast<uint8_t>(start >> 8);
  out[3] = static_cast<uint8_t>(start & 0xFFu);
  out[4] = static_cast<uint8_t>(count >> 8);
  out[5] = static_cast<uint8_t>(count & 0xFFu);
  const uint16_t crc = crc16(out, 6u);
  out[6] = static_cast<uint8_t>(crc & 0xFFu);
  out[7] = static_cast<uint8_t>(crc >> 8);
  outLength = kReadRequestLength;
  return true;
}

ModbusStatus parseReadResponse(const uint8_t* frame, size_t length,
                               uint8_t expectedSlave, uint8_t expectedFunction,
                               uint16_t* registers, size_t capacity,
                               size_t& registerCount) {
  return parseReadResponseImpl(frame, length, expectedSlave, expectedFunction,
                               registers, capacity, registerCount, nullptr);
}

ModbusStatus parseReadResponse(const uint8_t* frame, size_t length,
                               uint8_t expectedSlave, uint8_t expectedFunction,
                               uint16_t* registers, size_t capacity,
                               size_t& registerCount, uint8_t& exceptionCode) {
  return parseReadResponseImpl(frame, length, expectedSlave, expectedFunction,
                               registers, capacity, registerCount,
                               &exceptionCode);
}

AccumulatorState RtuFrameAccumulator::push(uint8_t byte) {
  // Any terminal state is consumed by the next byte, which starts a new frame.
  if (state_ != AccumulatorState::Incomplete) {
    reset();
  }
  if (length_ >= kCapacity) {
    reset();
    state_ = AccumulatorState::Error;
    return state_;
  }

  buffer_[length_++] = byte;

  if (length_ == 1u) {
    expectedLength_ = 0;
    return AccumulatorState::Incomplete;
  }
  if (length_ == 2u) {
    const uint8_t function = buffer_[1];
    if (isReadExceptionFunction(function)) {
      expectedLength_ = kExceptionResponseLength;
    } else if (isReadFunction(function)) {
      expectedLength_ = 0;  // byte count arrives as the third byte
    } else {
      reset();
      state_ = AccumulatorState::Invalid;
      return state_;
    }
    return AccumulatorState::Incomplete;
  }
  if (length_ == 3u && isReadFunction(buffer_[1])) {
    const uint8_t byteCount = buffer_[2];
    if (byteCount == 0 || (byteCount & 1u) != 0) {
      reset();
      state_ = AccumulatorState::Invalid;
      return state_;
    }
    if (byteCount > kMaxRegisterBytes) {
      reset();
      state_ = AccumulatorState::Error;
      return state_;
    }
    expectedLength_ = kExceptionResponseLength + byteCount;
  }

  if (expectedLength_ != 0 && length_ == expectedLength_) {
    if (!crcValid(buffer_, length_)) {
      reset();
      state_ = AccumulatorState::Invalid;
      return state_;
    }
    state_ = AccumulatorState::Complete;
    return state_;
  }
  return AccumulatorState::Incomplete;
}

void RtuFrameAccumulator::reset() {
  for (size_t i = 0; i < kCapacity; ++i) {
    buffer_[i] = 0;
  }
  length_ = 0;
  expectedLength_ = 0;
  state_ = AccumulatorState::Incomplete;
}

void RtuFrameAccumulator::timeoutReset() { reset(); }

}  // namespace modbus
}  // namespace agrirover
