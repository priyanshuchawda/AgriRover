# Security policy

## Scope

AgriRover runs a local control dashboard on the rover. It must not depend on a
cloud service, subscription or third-party API.

## Rules

1. **No secrets in Git.** Wi-Fi SSIDs/passwords, API tokens, device keys and
   calibration secrets must never be committed. Use ignored `secrets.h`,
   `.env`, or device-side LittleFS configuration.
2. **Control endpoints are disabled by default.** Until M6 authentication is
   implemented, the dashboard is a read-only preview and firmware exposes no
   actuator control API.
3. **Validate every command.** Accept only known modes and movement values;
   reject out-of-range PWM, durations and coordinates. Rejected commands must
   not change actuator state.
4. **Fail closed.** Loss of control link during manual mode, invalid readings,
   watchdog timeout and emergency stop must stop the rover.
5. **Bounded resources.** No unbounded request queues, no dynamic allocation
   in the safety path, and flash writes must be rate-limited.

## Reporting a vulnerability

Open a private GitHub security advisory for this repository. Do not publish
credentials or exploit details in a public issue.

## Current status

- Implemented: configuration validation, command rejection path, default-off
  outputs, no secrets in the repository.
- Planned: authenticated local sessions, secure configuration provisioning,
  rate limiting, command signing, audit log.
