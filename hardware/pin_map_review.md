# Whole-project ESP8266 pin review

## Decision

The owner-selected D0/D1/D2/D5/D6/D7 assignments are individually plausible
GPIO uses, but they do **not** form a complete pin map for all listed
peripherals. Several required functions have no safe, non-conflicting direct
pins. Keep `pin_map.template.h` undefined and treat
`motor_map.proposed.h` as a partial proposal, not a wiring diagram.

The ESP8266 boot-strapping pins are GPIO0 (D3), GPIO2 (D4), and GPIO15 (D8).
They must have the required levels during reset, so avoid attaching peripherals
that may drive them incorrectly. GPIO6–GPIO11 are used by module flash. D0 is
GPIO16: basic digital I/O works, but it has special limitations, including no
GPIO interrupt support. UART0 is GPIO1/TX and GPIO3/RX; UART1 on GPIO2 is
transmit-only. The ESP8266 has one ADC input, whose permissible voltage depends
on the NodeMCU board circuitry.

## Current owner-selected partial allocation

```mermaid
flowchart LR
  MCU[ESP8266 NodeMCU]
  MCU -->|D0 / GPIO16| TRIG[Ultrasonic TRIG]
  MCU -->|D1 / GPIO5| IN1[L298N IN1]
  MCU -->|D2 / GPIO4| IN2[L298N IN2]
  MCU -->|D5 / GPIO14| IN3[L298N IN3]
  MCU -->|D6 / GPIO12| IN4[L298N IN4]
  ECHO[Ultrasonic ECHO] -->|conditioned level| MCU
  MCU -->|D7 / GPIO13| ECHO
  MCU -.->|D1 / D2 conflict| I2C[OLED or I2C expansion]
  MCU -->|UART0 RX/TX conflict| UART[USB serial or RS485]
  MCU -->|single ADC| ADC[Battery or analog moisture]
  MCU -.->|D3 / D4 / D8 boot-sensitive| RES[Reserved unless reset-safe]
```

The diagram shows only the current partial assignment and the conflicts. It is
not a connect-everything diagram.

| NodeMCU pin | GPIO | Current proposed use | Review |
| --- | ---: | --- | --- |
| D0 | 16 | Ultrasonic TRIG | Plausible digital output; no interrupts needed for TRIG |
| D1 | 5 | L298N IN1 | Conflicts with common I²C SCL use |
| D2 | 4 | L298N IN2 | Conflicts with common I²C SDA use |
| D3 | 0 | Unassigned | Boot strap; reserve unless peripheral reset behavior is proven safe |
| D4 | 2 | Unassigned | Boot strap and UART1 TX; reserve |
| D5 | 14 | L298N IN3 | Plausible GPIO use |
| D6 | 12 | L298N IN4 | Plausible GPIO use |
| D7 | 13 | Ultrasonic ECHO | Input is plausible after owner-provided voltage conditioning |
| D8 | 15 | Unassigned | Boot strap; reserve unless peripheral reset behavior is proven safe |
| RX | 3 | USB/UART0 RX | Needed for serial debug or a full-duplex RS485/UART connection; cannot assume both |
| TX | 1 | USB/UART0 TX | Needed for serial debug or UART0/RS485; boot logs also use this pin |
| A0 | ADC | Unassigned | Only one analog input; board divider/range must be identified |
| GPIO6–GPIO11 | 6–11 | Flash interface | Do not use |

## Unresolved peripheral collisions

| Peripheral | Minimum signal needs | Pin-budget issue |
| --- | --- | --- |
| L298N | Four direction inputs; normally two enable inputs for the planned PWM speed control | Current proposal leaves ENA/ENB jumpers enabled and assigns no MCU speed-control outputs. The existing Blynk PWM request therefore has no physical output path. If using ENA/ENB for PWM, remove the jumpers and assign two PWM-capable outputs. |
| Ultrasonic module | TRIG and ECHO | Proposed D0/D7 pair is plausible. Confirm module marking; the ECHO voltage conditioning is owner-managed. D0 cannot be used for interrupt-based edge capture. |
| Two servos | Two timed signal outputs | No unallocated, low-risk direct GPIOs remain in the current map. Servo power must remain separate from ESP8266 GPIO. |
| OLED | Usually two I²C signals if this is an I²C model | Model/bus is unknown. D1/D2 are already assigned to L298N, and the pins cannot simultaneously serve both functions. |
| NPK RS485 | UART TX/RX, and possibly driver-enable | UART0 conflicts with USB serial/debug. UART1 cannot receive Modbus data and is on boot-sensitive GPIO2. Transceiver model and direction-control needs are unknown. |
| Pump relay | One output | No free direct pin with known safe reset behavior. Must default OFF. |
| Buzzer | One output, possibly PWM | No free direct pin with known safe reset behavior; drive type is unknown. |
| Battery/moisture analog sensing | One ADC channel per analog signal | ESP8266 has one ADC. If both signals are analog, they conflict unless moisture is supplied digitally/by the NPK probe or an external ADC is added. |
| Physical E-stop | Hardware power interruption plus optional status input | A software-only GPIO stop is not an independent actuator-power cut. |

## Candidate architecture to resolve the pin budget

If the owner wants all listed functions, the current direct four-pin motor map
needs revision or hardware expansion. One candidate is:

1. Put an I²C bus on D1/D2 and move L298N direction inputs to a 3.3 V
   compatible I/O expander. The expander outputs must default to all-low so
   reset or bus loss cannot command motion.
2. Use D5/D6 for L298N ENA/ENB PWM after removing and verifying the enable
   jumpers. This is needed if the Blynk speed slider is meant to change speed.
3. Put an I²C servo PWM controller and, if needed, an ADC on the same I²C bus.
   The OLED can share that bus only after its controller, voltage and I²C
   address are confirmed.
4. Resolve NPK serial separately: either isolate/switch UART0 away from the
   USB serial bridge during rover operation or add a suitable external UART
   interface. Select the RS485 transceiver and direction-control method from
   the actual sensor/module documentation.
5. Add GPIO expansion for the relay and buzzer, and ADC expansion if the
   moisture source is not digital/integrated.

This is a design option, not an approved schematic or final allocation. Check
logic thresholds, bus voltages, addresses, reset states, current ratings and
exact modules before selecting expansion hardware. The owner will handle the
power rails and ultrasonic ECHO conditioning.

## What the current firmware actually does

- Blynk sends commands through the Rover API/safety path, but no physical
  motor GPIO adapter is enabled.
- Sensor, pump, servo and buzzer adapters remain null; therefore physical
  obstacle stopping and actuator operation are not implemented yet.
- `motor_map.proposed.h` records the owner's partial direct-pin proposal only.
- No complete wiring diagram should be followed until the peripheral models
  and the expansion/UART/ADC choices are resolved.

## References

- [ESP8266 Arduino Core 3.1.2 reference](https://arduino-esp8266.readthedocs.io/en/3.1.2/reference.html)
- [ESP8266 Arduino Core 3.1.2 board boot-pin notes](https://arduino-esp8266.readthedocs.io/en/stable/boards.html)
- [Espressif ESP8266EX datasheet](https://documentation.espressif.com/0a-esp8266ex_datasheet_en.html)
