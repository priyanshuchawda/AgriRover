# Security policy

## Scope

AgriRover must work offline with no cloud service, subscription or third-party
API. The local dashboard helper binds to `127.0.0.1`; the ESP8266 firmware is
compiled but uncommissioned and exposes no physical actuator control endpoint.

## Rules

1. **No secrets in Git.** Wi-Fi SSIDs/passwords, API tokens, device keys and
   calibration secrets must never be committed. Use ignored `secrets.h`,
   `.env`, or device-side LittleFS configuration.
2. **Control endpoints are disabled by firmware default.** The functional
   control API exists only in the local native bridge for simulation. It
   requires a runtime session cookie, same-origin check and CSRF token. Do not
   port it unchanged to the device.
3. **Validate every command.** Accept only known modes, movements and bounded
   PWM values; reject unknown modes, stale IDs and conflicting fields.
   Rejected commands must not change actuator state.
4. **Fail closed.** Loss of control link during manual mode, invalid readings,
   watchdog timeout, command expiry and emergency stop must stop the rover.
5. **Bounded resources.** The core uses fixed-size state and no dynamic
   allocation. API bodies, telemetry, sessions and rate-limit buckets are
   bounded; see `docs/memory_budget.md`.
6. **Local only.** Do not expose the dashboard through a tunnel, reverse proxy
   or public interface. The Python helper has no TLS and no persistent user
   database.

## Current status

- Implemented: config validation, strict command parser, session/CSRF checks,
  rate limiting, bounded bodies, default-off outputs, no committed secrets.
- Not implemented on production firmware: authenticated HTTP control, secure
  provisioning, command signing and an audit log.
- Not verified: device-side Wi-Fi security, TLS, flash-write budgeting and
  runtime heap under real load.

## Reporting a vulnerability

Open a private GitHub security advisory for this repository. Do not publish
credentials or exploit details in a public issue.
