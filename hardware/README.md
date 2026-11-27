# Hardware folder

This folder contains **templates**, not approved schematics.

- `pin_map.template.h` — all pins explicitly undefined.
- `BOM.md` — inventory with confirmed/unknown fields.
- `wiring.md` — rules and open questions; no fabricated wiring diagram.

Do not connect actuators using these files. Firmware drivers remain disabled
until `docs/hardware_requirements.md` is resolved and an owner approves the
electrical design.
