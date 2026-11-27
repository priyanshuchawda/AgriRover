# Calibration template

Do not fill this file with guesses. Every value must come from a datasheet, a
measurement, or an owner-approved engineering decision. Values used in tests
are fixtures, not calibration data.

## Required before actuators can be enabled

| Field | Unit | Source required | Value | Approved by | Date |
| --- | --- | --- | --- | --- | --- |
| `moistureTargetPct` | % | crop requirement | — | — | — |
| `moistureHysteresisPct` | % | crop/soil trial | — | — | — |
| `irrigationNominalMs` | ms | pump flow test | — | — | — |
| `irrigationMaxMs` | ms | pump rating + safety margin | — | — | — |
| `irrigationCooldownMs` | ms | soil drainage test | — | — | — |
| `obstacleStopCm` | cm | chassis turning radius + brake test | — | — | — |
| `distancePlausibleMaxCm` | cm | ultrasonic datasheet | — | — | — |
| `lowBatteryV` | V | battery arrangement + discharge curve | — | — | — |
| `sensorTimeoutMs` | ms | sensor response time | — | — | — |
| `watchdogTimeoutMs` | ms | loop timing measurement | — | — | — |
| `maxMotorPwm` | 0–255 | motor/driver test | — | — | — |

## Sensor-specific calibration

| Sensor | Raw range | Conversion | Offset | Scale | Verified |
| --- | --- | --- | --- | --- | --- |
| Soil moisture | — | — | — | — | ☐ |
| Soil temperature | — | — | — | — | ☐ |
| NPK nitrogen | — | Modbus register pending | — | — | ☐ |
| NPK phosphorus | — | Modbus register pending | — | — | ☐ |
| NPK potassium | — | Modbus register pending | — | — | ☐ |
| Battery divider | — | measured divider ratio | — | — | ☐ |
| Ultrasonic echo | — | temperature compensation? | — | — | ☐ |

## Procedure

1. Record the exact instrument and conditions used.
2. Take multiple samples across the expected range.
3. Fit or verify the conversion, then commit the result here.
4. Update `Config` loading code in the same commit.
5. Re-run `pio test -e native -f test_native`.

## Staged device values

The embedded firmware exposes `GET` and `POST /api/calibration` behind an
authorized setup session. It accepts only the bounded, validated fields listed
below and stores them in a CRC-checked LittleFS record:

| Field | Unit |
| --- | --- |
| `moistureTargetPct` | % |
| `moistureHysteresisPct` | % |
| `irrigationNominalMs` | ms |
| `irrigationMaxMs` | ms |
| `irrigationCooldownMs` | ms |
| `obstacleStopCm` | cm |
| `lowBatteryV` | V |
| `sensorTimeoutMs` | ms |

These values are **staged only**. The API response reports
`"applied": false`, and no code path copies them into the active `Config` or
enables actuators. Removing an invalid value or failing a check leaves the
previous staged record intact. Hardware-specific values such as Modbus
registers, divider ratios, pulse widths and pin numbers have no remote setter
and remain unconfigured.
