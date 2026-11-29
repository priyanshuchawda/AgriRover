# Bill of materials (inventory, not approved design)

| # | Item | Qty | Confirmation | Open data |
| --- | --- | --- | --- | --- |
| 1 | ESP8266 NodeMCU board | 1 | Owner has board | Exact revision/silkscreen, flash mode |
| 2 | Yellow BO DC geared motor | 4 | Owner reports 6 V motors | Rated/stall current |
| 3 | Acrylic 4WD chassis | 1 | Confirmed | Wheel diameter, encoder provision |
| 4 | 18650 lithium-ion cell | 2 | Owner reports 3.7 V cells | Series/parallel, capacity, discharge rating, charger |
| 5 | L298N motor driver | 1 | Owner-provided photos | Board revision, jumper positions, logic supply |
| 6 | NPK soil sensor | 1 | Model pending | Datasheet, supply, Modbus map, connector |
| 7 | OLED display | 1 | Owner has display | Controller, resolution, I²C address/SPI pins |
| 8 | Servo motor | 2 | Owner has servos | Model, torque, current, travel limits |
| 9 | Ultrasonic sensor | 1 | Owner suspects HC-SR04 from appearance | Confirm model, voltage, range, ECHO level |
| 10 | Water pump | 1 | Owner has pump | Voltage, current, polarity |
| 11 | Mini360/MP2307 buck | 1 | Owner reports module | Measured output, current rating |
| 12 | Buzzer | 1 | Owner has buzzer | Active/passive, voltage |
| 13 | RS485 transceiver | TBD | Not confirmed | 3.3 V logic device or level shifting |
| 14 | Logic-level MOSFET + flyback | TBD | Not confirmed | Pump switching design |
| 15 | Protection fuse/switch | TBD | Not confirmed | Battery/actuator protection |
| 16 | Limit switches | TBD | Not confirmed | Probe position feedback |
| 17 | Wheel encoders | Optional | Not confirmed | Map accuracy claim depends on this |
| 18 | Hardware E-stop | Recommended | Not confirmed | Actuator power cut design |

No current, torque or register values are listed because none were provided.
Do not infer them from similarly named modules.

Owner-selected first-stage pins are recorded in `motor_map.proposed.h` and
`wiring.md`: D1/GPIO5 (IN1), D2/GPIO4 (IN2), D5/GPIO14 (IN3) and D6/GPIO12
(IN4), with ENA/ENB jumpers proposed; ultrasonic TRIG is D0/GPIO16 and ECHO is
D7/GPIO13 through a verified divider/level shifter. These are not electrically
verified connections or active firmware outputs.
