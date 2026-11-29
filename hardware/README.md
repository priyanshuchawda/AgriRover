# Hardware folder

This folder contains **templates**, not approved schematics.

- `pin_map.template.h` — all pins explicitly undefined.
- `pin_map_review.md` — complete GPIO/serial/ADC budget audit and expansion options.
- `motor_map.proposed.h` — owner's partial L298N/ultrasonic pin proposal; not a whole-rover wiring diagram.
- `BOM.md` — inventory with confirmed/unknown fields.
- `wiring.md` — partial proposed motor/sensor pins, safety rules and unresolved wiring.

Do not connect actuators using these files. Firmware drivers remain disabled
until `docs/hardware_requirements.md` is resolved and an owner approves the
electrical design.
