# Wiring rules — motor map selected, physical wiring pending

## Status

The owner selected a partial L298N direction map (D1/D2/D5/D6), with ENA and
ENB jumpers proposed, plus ultrasonic D0/D7. The whole-project pin budget
review found that these do not leave enough safe direct pins for all listed
peripherals. See [the pin-map review](pin_map_review.md). This is not a
complete or verified wiring diagram and is not enabled in firmware. See
`pin_map.template.h` for the still-unassigned whole-rover pin map.

## Owner-selected first-stage L298N inputs

| L298N terminal | NodeMCU label | GPIO | Proposed direction use |
| --- | --- | ---: | --- |
| IN1 | D1 | 5 | Left channel direction input 1 |
| IN2 | D2 | 4 | Left channel direction input 2 |
| IN3 | D5 | 14 | Right channel direction input 1 |
| IN4 | D6 | 12 | Right channel direction input 2 |
| ENA / ENB | Jumper installed | — | Fixed enable, if verified on this exact module |
| GND | GND | — | Common reference, verify wiring |

## Owner-selected ultrasonic pins

| Sensor terminal | NodeMCU label | GPIO | Proposed connection |
| --- | --- | ---: | --- |
| TRIG | D0 | 16 | ESP8266 digital output |
| ECHO | D7 | 13 | ESP8266 input through a verified divider/level shifter |
| VCC | 5 V rail | — | Only if the module marking/datasheet confirms HC-SR04 and its supply range |
| GND | Common GND | — | Share reference with ESP8266 |

The sensor only appears to be an HC-SR04; confirm its marking before applying
power. The owner will provide the booster/supply rails and ECHO voltage
conditioning. Do not connect ECHO to D7 until the owner's divider or level
shifter is in place and the ESP8266-side voltage is safe. GPIO16/D0 does not
support interrupts; keep it as the trigger output and use a non-blocking ECHO
acquisition implementation.

The left/right assignment is a proposed software convention. Check wheel
rotation with the chassis safely supported and actuator power disconnected
before correcting direction conventions. Do not use this table as a power-up
checklist: board revision, L298N terminal labels, jumper positions, motor
current and battery wiring remain unverified.

## Rules before any wiring

1. Keep the ESP8266 USB/serial download connector isolated from actuator power.
2. Verify boot-strap pins (GPIO0, GPIO2, GPIO15) are not driven by loads during
   reset. Treat GPIO6–GPIO11 as unavailable.
3. Do not drive a 5 V MAX485 logic input directly from ESP8266 GPIO. Use a
   3.3 V logic transceiver or verified level shifting.
4. L298N logic supply and motor supply must match the owner's board jumper
   configuration; confirm from a photo before powering.
5. Servos and pump need their own correctly rated supply path, not ESP GPIO.
6. Add flyback protection for every inductive load.
7. Add a fuse and physical switch on the battery output.
8. A physical emergency stop must remove actuator power independently of
   firmware.
9. Probe movement requires limit-switch or position feedback before it can be
   considered safe.
10. Never power the rover on its wheels while debugging actuators.

## Pending physical verification

- ESP8266 board pin labels and flash mode.
- Exact NodeMCU revision and confirmation D1/D2/D5/D6/D0/D7 are available.
- Clear L298N terminal labels and ENA/ENB jumper settings.
- Motor rated/stall current and battery configuration/supply wiring.
- NPK sensor pinout and supply range.
- Ultrasonic model marking; owner is responsible for supply rails and ECHO conditioning.
- OLED bus choice.
- Battery arrangement and charger.
- Pump and servo current ratings.
