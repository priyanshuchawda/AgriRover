# Controller feasibility: ESP8266 vs ESP32

## Decision

**ESP8266 NodeMCU is the final controller for this project.** The comparison
below is retained for engineering traceability. Do not switch to ESP32 without
explicit owner authorization.

Authoritative reference used:
[Arduino ESP8266 Reference](https://arduino-esp8266.readthedocs.io/en/latest/reference.html).

## Comparison

| Capability | ESP8266 NodeMCU | ESP32 / ESP32-S3 | Impact on AgriRover |
| --- | --- | --- | --- |
| GPIO budget | 0–16 with boot-strapping constraints; 6–11 generally reserved for flash | Much larger usable set | Needs I²C GPIO expansion or careful reuse on ESP8266 |
| UART | UART0 (GPIO1 TX / GPIO3 RX, swappable); UART1 is TX-only on GPIO2 | Multiple full UARTs | RS485 + debug must share/schedule; never assume 3 full UARTs |
| ADC | One user ADC; input range board-dependent; readings may be cached ~5 ms when Wi-Fi is active | Multiple ADC channels | Battery and moisture cannot both use dedicated onboard ADCs |
| PWM | Software PWM on pins 0–16, default ~1 kHz; CPU cost rises with channels/frequency | Hardware LED PWM/peripherals | Keep motor PWM low-frequency and minimal; prefer driver enable pins |
| Interrupts | Supported except GPIO16; ISRs need `IRAM_ATTR`, no `delay`/`yield`, <1 ms | More flexible | Avoid edge-counting encoders until validated |
| Memory | Constrained heap; `String`/vectors risky | Larger RAM | Core uses fixed POD structs and no dynamic allocation |

## ESP8266 constraints that matter here

1. **Boot-mode pins:** GPIO0, GPIO2 and GPIO15 influence boot mode. Never tie
   actuators or transceivers to them without a verified design.
2. **Flash pins:** GPIO6–GPIO11 are normally unavailable; NodeMCU 1.0 may break
   out 9/11 only under DIO flash mode. Treat them as unusable.
3. **One ADC:** use it for either battery sensing or a moisture sensor, not
   both. External I²C ADC is the cleaner expansion path.
4. **Serial:** `Serial` uses UART0. `Serial1` can transmit on GPIO2 but cannot
   receive. Modbus RTU over RS485 needs a receive path, so UART0 must be
   allocated deliberately (or a carefully tested software serial used).
5. **Wi-Fi + analogRead:** frequent `analogRead()` can starve Wi-Fi. Poll slowly
   and cache results.
6. **Software PWM:** motor direction can use plain GPIO; PWM should be applied
   to one enable line per driver channel, not four independent high-frequency
   outputs.

## Mitigations adopted

- Put all decision logic in portable code; pin decisions remain in an
  unapproved template (`hardware/pin_map.template.h`).
- Plan an I²C GPIO expander (e.g. PCF8574/MCP23008 class) for direction/servo
  enable lines if GPIO pressure is too high. Part choice and addresses must be
  verified, not assumed.
- Use a **3.3 V logic** RS485 transceiver (e.g. MAX3485-class) or verified
  level shifting instead of a 5 V MAX485 module driven directly from ESP8266
  GPIO. Exact part and wiring remain unverified.
- Keep actuator drivers disabled in firmware until the above is confirmed.

## What is *not* decided

- Actual GPIO numbers, I²C addresses, UART swap choice.
- Whether wheel encoders are installed.
- Whether the OLED is I²C or SPI and its controller type.
- NPK sensor voltage, baud rate, parity, slave ID and register map.
- Battery arrangement (series vs parallel) and voltage sensing divider.
