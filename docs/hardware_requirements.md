# Hardware requirements — confirmed vs unknown

This is the single source of truth for hardware facts. **Unknown fields must
stay unknown until a datasheet, photo or measurement is supplied.** Values in
tests, the dashboard and examples are simulated only.

## Confirmed by owner

| Component | Confirmed fact | Status |
| --- | --- | --- |
| Controller | ESP8266 NodeMCU | Fixed target; exact board revision pending |
| Chassis | Acrylic 4WD | Confirmed |
| Motors | Four DC geared motors | Ratings unknown |
| Battery | Two lithium-ion cells | **Series/parallel arrangement unknown** |
| NPK sensor | Exists | Model, voltage, registers unknown |
| OLED | Exists | Controller, resolution, bus unknown |
| Motor driver | L298N | Board photo pending |
| Servos | Two servo motors | Model and torque unknown |
| Ultrasonic | Exists | Exact model unknown |
| Water pump | Exists | Voltage and current unknown |
| Buck converter | Mini360 / MP2307 | Output setting and wiring unknown |
| Buzzer | Exists | Drive type (active/passive) unknown |
| RS485 | Mentioned in brief | Module/voltage not confirmed |

## Required from owner before driver finalization

| Item | Needed information | Why it blocks |
| --- | --- | --- |
| NPK sensor | Photo, model number, datasheet, baud/parity, slave ID, register addresses, supply voltage | Cannot implement Modbus request frames |
| ESP8266 board | Exact silkscreen labels and board revision | Pin map and boot-pin safety |
| Motors | Voltage, rated current, stall current | Driver sizing and PWM limit |
| Battery | Cell arrangement, capacity, discharge rating, connector, charger | Low-voltage threshold and current protection |
| Servos | Model, torque, operating voltage, current | Power budget and travel limits |
| OLED | Controller (SSD1306/SH1106/etc.), resolution, I²C address or SPI pins | Display driver choice |
| Ultrasonic | Exact model and voltage | Timing, trigger/echo circuit, plausibility bounds |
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
