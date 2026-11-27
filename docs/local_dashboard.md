# Offline dashboard

The files in `data/` are served by two independent, same-origin transports:

- **Simulation** — a loopback Python server driving the real portable `Rover`
  core through `.pio/build/native_bridge/program`.
- **Device** — the ESP8266 firmware serves the same assets from LittleFS via
  `EmbeddedServer`. No cloud or CDN is used by either path.

The dashboard detects the transport from `/api/state` and never reads session
tokens from JavaScript.

## Simulation start

Build the bridge and start the local-only server:

```bash
pio run -e native_bridge
python scripts/serve_dashboard.py --port 8000
```

Then open `http://127.0.0.1:8000/`. PowerShell users can run
`.\scripts\build_bridge.ps1` first. The `SIMULATION ONLY` badge is fixed in this
mode. Fault injection is available here only.

## Device transport

Build firmware and the dashboard filesystem image:

```bash
pio run -e nodemcuv2
pio run -e nodemcuv2 -t buildfs
```

This project does not authorize flashing. Once an owner flashes the image to a
board, the device starts an always-available provisioning AP named
`AgriRover-%04X`, where the suffix is derived from the ESP chip ID. The AP
password is a runtime setup key printed once on Serial at boot. It is also the
key accepted by `POST /api/session`. The device dashboard exposes a password
field in the provisioning panel for that key; it is hidden in simulation and
cleared immediately after a successful session.

The dashboard shows `DEVICE · UNCOMMISSIONED` until a commissioned transport is
reported. Actuator controls are disabled in that state; telemetry, diagnostics,
history and safety controls remain visible. The firmware currently has no
remote commissioning setter, so this state is the production default.

## Controls

- **Monitor / Manual / Autonomous** — mode selection. Mode-only changes are
  safe while disarmed; motion and mission starts still require `Arm`.
- **Arm / Disarm** — explicit arming state. E-stop release and fault recovery
  always leave the rover disarmed.
- **Hold-to-drive** — movement stops on pointer release, pointer cancel, tab
  hide, heartbeat loss and command expiry.
- **Start mission** — runs the deadline-driven autonomous controller. Irrigation
  uses moisture hysteresis, bounded duration, cooldown and settling.
- **Emergency stop / Release / Recover** — E-stop is latched; release requires
  a fresh heartbeat, explicit arm and fresh command before motion resumes.
- **Diagnostics** — fault, actuator error, last rejected command, link and
  heartbeat state, pump runtime, mission elapsed time, wall-clock validity,
  device time and commissioning state. Unknown fields display `not configured`.
- **History** — bounded 50-point SVG chart with an accessible text summary and
  table. NPK, temperature and timing fields are shown when present.
- **CSV export** — probes `/api/history.csv` with same-origin credentials. It is
  enabled only when the endpoint returns data; a 401 is reported as requiring
  an authorized setup session. Tokens are never exposed to JavaScript.
- **Provisioning & calibration** — collapsible panel for Wi-Fi SSID/password,
  wall-clock epoch seconds and read-only calibration placeholders. The POST
  controls are shown only on a device transport and handle 401/404 without
  leaking credentials.

## HTTP surface

| Path | Method | Simulation | Device | Purpose |
| --- | --- | --- | --- | --- |
| `/`, `/style.css`, `/app.js` | GET | Yes | Yes | offline dashboard assets |
| `/api/health` | GET | Yes | Yes | transport health probe |
| `/api/state` | GET | Yes | Yes | bounded telemetry, transport and history |
| `/api/session` | POST | Yes | Yes | runtime setup-key/cookie session |
| `/api/command` | POST | Yes | Yes | strictly validated command; session, origin and CSRF required |
| `/api/heartbeat` | POST | Yes | Yes | refreshes the control link |
| `/api/scenario` | POST | Yes | No | deterministic simulation fault injection |
| `/api/reset` | POST | Yes | No | test-only simulated rover restart |
| `/api/provision` | POST | No | Yes | applies Wi-Fi credentials and reconnects STA |
| `/api/time` | POST | No | Yes | stages a wall-clock epoch in seconds |
| `/api/calibration` | GET/POST | No | Yes | reads/stages validated calibration values; never applies them |
| `/api/history.csv` | GET | Probe only | Yes | bounded CSV sample export |

State-changing requests require a session cookie and same-origin checks. The
firmware injects monotonic command IDs and CSRF tokens into command bodies on
the server; clients cannot supply or read those tokens. Bodies are bounded.

## Security limits

There is no TLS, cloud dependency, persistent user database or command signing.
The AP setup key is printed locally on Serial. Do not expose the dashboard port
through a tunnel or the Internet. See [SECURITY.md](../SECURITY.md).
