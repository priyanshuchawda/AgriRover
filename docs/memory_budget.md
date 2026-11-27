# Memory and bounded-resource budget

## Static firmware size

`pio run -e nodemcuv2` reports linker-estimated static usage. It is **not** a
measurement of runtime free heap or stack headroom.

| Build | Static RAM | Flash |
| --- | --- | --- |
| Baseline before hardening | 28,340 / 81,920 B (34.6%) | 268,011 / 1,044,864 B (25.7%) |
| Current hardened build | 28,536 / 81,920 B (34.8%) | 269,979 / 1,044,864 B (25.8%) |
| Delta | +196 B | +1,968 B |

## Runtime heap — not yet measured

No board has been flashed, so `ESP.getFreeHeap()`, peak stack depth,
fragmentation and Wi-Fi driver buffer pressure are unknown. They must be
measured on commissioned hardware before deployment. The portable core uses
fixed-size POD state and no `new`, `malloc`, `String`, `std::vector` or
unbounded queue; that reduces risk but does not replace measurement.

## Bounded buffers and structures

| Boundary | Limit |
| --- | --- |
| `ApiResponse::body` | 2,048 bytes |
| `ApiGateway::kMaxBodyLength` | 256 bytes |
| Local Python server request body | 512 bytes, restrictive character set |
| `ApiGateway::kSessionCount` | 4 |
| `ApiGateway::kBucketCount` | 8 |
| Telemetry history | fixed-size ring in the core |
| Mission duration / samples / irrigation | explicit deadlines and budgets |

The local dashboard bridge runs on the host, not on the ESP8266. Its Python
process memory is outside this firmware budget.
