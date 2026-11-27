# agrirover_protocol

Portable Modbus RTU helpers for AgriRover. This library has no Arduino or
board headers, performs no dynamic allocation, and uses only fixed-size buffers.

## Scope and provenance

The CRC16 polynomial (`0xA001`), initial value (`0xFFFF`), little-endian frame
CRC, Function 03/04 layouts and exception-response layout are **derived from the
Modbus application protocol**. They are not hardware-specific and do not depend
on any NPK sensor datasheet.

This module deliberately contains **no** slave IDs, register addresses, register
counts, baud rates, scaling factors or calibration values. Every such value is a
caller-supplied argument. The only fixed limit is a bounded protocol guard of
64 registers (128 data bytes), giving a maximum 133-byte read response.

## Public API

All names are in `agrirover::modbus` (header `agrirover/modbus.h`):

- Constants: `kReadHoldingRegisters`, `kReadInputRegisters`, `kExceptionFlag`,
  `kReadRequestLength`, `kExceptionResponseLength`, `kMaxRegisters`,
  `kMaxRegisterBytes`, `kMaxReadResponseLength`.
- `uint16_t crc16(const uint8_t*, size_t)`
- `bool crcValid(const uint8_t*, size_t)`
- `bool buildReadRequest(uint8_t slave, uint8_t function, uint16_t start,
  uint16_t count, uint8_t* out, size_t capacity, size_t& outLength)`
- `enum class ModbusStatus` and:
  - `ModbusStatus parseReadResponse(const uint8_t*, size_t, uint8_t, uint8_t,
    uint16_t*, size_t, size_t&)`
  - `ModbusStatus parseReadResponse(const uint8_t*, size_t, uint8_t, uint8_t,
    uint16_t*, size_t, size_t&, uint8_t& exceptionCode)`
- `enum class AccumulatorState` and `class RtuFrameAccumulator` with
  `push()`, `reset()`, `timeoutReset()`, `frame()`, `length()`, `state()` and
  `expectedLength()`.

`RtuFrameAccumulator` is non-blocking: it accepts one byte per `push()` and
infers frame length from Function 03/04 headers (including exception frames), so
it needs no silence timer. A terminal `Complete`, `Invalid` or `Error` state is
consumed by the next `push()`, which starts a fresh frame. `timeoutReset()`
discards a stalled partial frame.
