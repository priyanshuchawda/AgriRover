# Memory and bounded-resource budget

## Static firmware size

`pio run -e nodemcuv2` reports linker-estimated static usage. It is **not** a
measurement of runtime free heap or stack headroom. The current build includes
the embedded HTTP server, Wi-Fi stack, auth/persistence, history and CSV paths.

| Build | Static RAM | Flash |
| --- | --- | --- |
| Baseline before hardening | 28,340 / 81,920 B (34.6%) | 268,011 / 1,044,864 B (25.7%) |
| Hardened core before embedded transport | 28,536 / 81,920 B (34.8%) | 269,979 / 1,044,864 B (25.8%) |
| Embedded transport build | 37,940 / 81,920 B (46.3%) | 358,443 / 1,044,864 B (34.3%) |
| Delta from baseline | +9,600 B | +90,432 B |

The dashboard filesystem is built separately with
`pio run -e nodemcuv2 -t buildfs`. The resulting `littlefs.bin` is 1,024,000 B
and occupies a reserved filesystem partition, so it is not included in the
firmware flash figures above.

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
| Embedded server request reconstruction | 320 bytes, then API bound applies |
| Embedded telemetry augmentation | 4,096 bytes |
| Embedded CSV response | 8,192 bytes |
| Sample store | 32 × 80 B CRC-checked records (2,560 B) |
| Recent history in `/api/state` | 50 records |
| `ApiGateway::kSessionCount` | 4 |
| `ApiGateway::kBucketCount` | 8 |
| Local Python server request body | 512 bytes, restrictive character set |
| Mission duration / samples / irrigation | explicit deadlines and budgets |

The local dashboard bridge runs on the host, not on the ESP8266. Its Python
process memory is outside this firmware budget.
