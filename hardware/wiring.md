# Wiring rules — no approved diagram yet

## Status

A wiring diagram is intentionally **not** published. Pin numbers, supply
voltages and current ratings are unverified. See `pin_map.template.h`.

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

## Pending diagram inputs

- ESP8266 board pin labels and flash mode.
- Motor driver photo and jumper settings.
- NPK sensor pinout and supply range.
- Ultrasonic model and echo voltage.
- OLED bus choice.
- Battery arrangement and charger.
- Pump and servo current ratings.
