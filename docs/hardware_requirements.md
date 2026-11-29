# Hardware requirements — confirmed vs unknown

This is the single source of truth for hardware facts. **Unknown fields must
stay unknown until a datasheet, photo or measurement is supplied.** Values in
tests, the dashboard and examples are simulated only.

## Confirmed by owner

| Component | Confirmed fact | Status |
| --- | --- | --- |
| Controller | ESP8266 NodeMCU | Fixed target; exact board revision pending |
| Chassis | Acrylic 4WD | Confirmed |
| Motors | Four yellow BO 6 V DC geared motors (owner-provided) | Rated and stall current unknown |
| Battery | Two 18650 3.7 V lithium-ion cells (owner-provided) | **Series/parallel arrangement, capacity and discharge rating unknown** |
| NPK sensor | Exists | Model, voltage, registers unknown |
| OLED | Exists | Controller, resolution, bus unknown |
| Motor driver | L298N module (owner-provided photos) | Board revision and jumper configuration must be checked before power-up |
| Servos | Two servo motors | Model and torque unknown |
| Ultrasonic | Owner suspects HC-SR04 from appearance | Exact model/marking and supply range unverified |
| Water pump | Exists | Voltage and current unknown |
| Buck converter | Mini360 / MP2307 (owner-provided) | Output setting, current rating and wiring unknown |
| Buzzer | Exists | Drive type (active/passive) unknown |
| RS485 | Mentioned in brief | Module/voltage not confirmed |

## Owner-selected first-stage motor map

The owner selected the following proposed direction-input map for the first
ESP8266/L298N implementation. NodeMCU Dx labels are shown with their ESP8266
GPIO numbers to avoid ambiguity:

| L298N input | NodeMCU label | ESP8266 GPIO | Status |
| --- | --- | ---: | --- |
| IN1 | D1 | 5 | Owner-selected; board wiring not yet verified |
| IN2 | D2 | 4 | Owner-selected; board wiring not yet verified |
| IN3 | D5 | 14 | Owner-selected; board wiring not yet verified |
| IN4 | D6 | 12 | Owner-selected; board wiring not yet verified |
| ENA, ENB | Jumpers installed | — | Owner proposes fixed enable; inspect module before connecting power |
| GND | GND | — | Common ground required; verify the actual connections |

The owner also selected D0/GPIO16 for ultrasonic TRIG and D7/GPIO13 for ECHO.
This is recorded as proposed in `hardware/motor_map.proposed.h`. The owner
will handle the booster, supply rails and ECHO voltage conditioning. Do not
connect ECHO until the owner-provided conditioning keeps the ESP8266 input
within its allowed electrical range. The module still needs its marking
confirmed before treating it as an HC-SR04. GPIO16/D0 supports basic digital
I/O but not interrupts, so any future ECHO acquisition must respect that pin
limitation and remain non-blocking.

This map is not yet an enabled firmware pin map. Confirm the exact NodeMCU
revision, available pins, L298N terminal labels and jumper positions, motor
current, battery arrangement and supply wiring before connecting or energizing
the motor supply. The photographs identify the broad component types but do
not establish these electrical details. Blynk Cloud is selected as the first
remote command transport; see [Blynk control](blynk_control.md). The local
dashboard remains the offline control and provisioning interface.

## Required from owner before driver finalization

| Item | Needed information | Why it blocks |
| --- | --- | --- |
| NPK sensor | Photo, model number, datasheet, baud/parity, slave ID, register addresses, supply voltage | Cannot implement Modbus request frames |
| ESP8266 board | Exact silkscreen labels and board revision | Pin map and boot-pin safety |
| Motors | Voltage, rated current, stall current | Driver sizing and PWM limit |
| Battery | Cell arrangement, capacity, discharge rating, connector, charger | Low-voltage threshold and current protection |
| Servos | Model, torque, operating voltage, current | Power budget and travel limits |
| OLED | Controller (SSD1306/SH1106/etc.), resolution, I²C address or SPI pins | Display driver choice |
| Ultrasonic | Confirm module marking/model; owner handles supply and ECHO conditioning | Timing and plausibility bounds |
| Water pump | Voltage, current, polarity | MOSFET/driver and flyback protection |
| L298N | Clear board photo, jumper positions | Logic supply and enable-bridge wiring |
| Moisture | Whether integrated into NPK sensor | ADC allocation |
| Wheel encoders | Present or not | Map labelling: estimated vs measured position |
| Limit switches | Present or not | Probe position feedback |
| E-stop | Present or not | Hardware latch implementation |

## Explicitly not invented

- NPK Modbus register addresses or scaling coefficients.
- Battery voltage threshold (the `6.6` value in tests is a **fixture**).
- Motor stall current, servo torque, pump current.
- Pin assignments — see `hardware/pin_map.template.h`.
- The ultrasonic module is HC-SR04 — this is an owner suspicion pending
  marking/datasheet confirmation; the proposed D0/D7 map is in
  `hardware/motor_map.proposed.h`.
- Sensor calibration curves and soil-target values.
- Ultrasonic maximum range (the `400 cm` config value is a software
  plausibility bound, not a datasheet claim).

## Safety gate

Until every relevant row is resolved, `src/main.cpp` uses null adapters and
`Config{}` remains invalid. `Rover::begin()` therefore returns `false` and all
outputs stay OFF. This is intentional. Networking, telemetry, logging and
staged calibration remain available; none of them can commission actuators or
convert a portable driver-logic unit into a physical output.

The libraries under `lib/agrirover_drivers/` and `lib/agrirover_protocol/`
contain hardware-independent mapping, validation and framing helpers. They have
no pin numbers, slave IDs, register addresses, calibration constants or board
headers, and are not wired into firmware outputs.
