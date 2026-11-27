# Local simulation dashboard

The files in `data/` are a functional **offline simulation console**, not a
production ESP8266 web server. They drive the same portable `Rover` core as the
native tests through `.pio/build/native_bridge/program`.

## Start it

Build the bridge and start the local-only server:

```bash
pio run -e native_bridge
python scripts/serve_dashboard.py --port 8000
```

Then open `http://127.0.0.1:8000/`. PowerShell users can run
`.\scripts\build_bridge.ps1` first. There is no cloud dependency, CDN, frontend
package manager or Wi-Fi credential in this path.

## Controls

- **Monitor / Manual / Autonomous** — mode selection. Mode-only changes are
  safe while disarmed; motion and mission starts still require `Arm`.
- **Arm / Disarm** — explicit arming state. E-stop release and fault recovery
  always leave the rover disarmed.
- **Hold-to-drive** — movement stops on pointer release, pointer cancel, tab
  hide, heartbeat loss and command expiry. Speed is clamped by the core.
- **Start mission** — runs the deadline-driven autonomous controller. NPK is
  informational only; irrigation uses moisture hysteresis, bounded duration,
  cooldown and settling.
- **Emergency stop / Release / Recover** — E-stop is latched. Release requires
  a fresh heartbeat, an explicit arm and a fresh command before motion resumes.
- **Fault injection** — deterministic sensor, actuator, network and timing
  scenarios. Values are synthetic test data, not hardware specifications.
- **Sampling history** — bounded local event list with state, moisture, sample
  count, pump state and fault.

The `SIMULATION ONLY` badge is always visible. No physical GPIO, Modbus,
actuator driver or production firmware endpoint is used.

## HTTP surface

| Path | Method | Purpose |
| --- | --- | --- |
| `/`, `/style.css`, `/app.js` | GET | offline assets; sets a runtime session cookie |
| `/api/health` | GET | local simulation health probe |
| `/api/state` | GET | bounded telemetry and sample history |
| `/api/session` | POST | issues a runtime session cookie |
| `/api/heartbeat` | POST | refreshes the control link |
| `/api/command` | POST | strictly validated command; requires session, origin and CSRF token |
| `/api/scenario` | POST | injects a deterministic simulation scenario |
| `/api/reset` | POST | test-only restart of the simulated rover |

All state-changing routes require a session cookie and same-origin check.
Bodies are bounded to 512 bytes with a restrictive character set. The server
binds to `127.0.0.1` only.

## Security limits

This helper is for local engineering only. It has **no TLS**, no Internet
exposure, no persistent user database and no command signing. The session token
is generated at process start and is never committed. Do not port these
handlers unchanged to the ESP8266 or expose the port through a tunnel. The
production firmware remains uncommissioned with null actuator adapters.
