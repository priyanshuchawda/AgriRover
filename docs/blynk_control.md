# Blynk Cloud control transport

The ESP8266 firmware includes a Blynk Cloud command transport using the
official Blynk library. Blynk commands go through `Rover::submitCommand()`;
they do not access GPIO directly or bypass command validation, arming, the
safety supervisor or commissioning gate. Physical motor outputs remain
disabled by the current null adapters.

## Credentials and Wi-Fi

1. Create a Blynk template for ESP8266 and a device from that template.
2. In the existing local `include/secrets.h`, fill in the Blynk template ID,
   template name and device auth token. This file already contains the
   Windows-connected Wi-Fi credentials and is ignored by git. Keep those local
   Wi-Fi definitions and never commit either secret.
3. For a fresh checkout without `include/secrets.h`, copy
   `include/secrets.example.h` and add `AGRIROVER_WIFI_SSID` and
   `AGRIROVER_WIFI_PASSWORD` definitions if compile-time Wi-Fi provisioning is
   desired. Alternatively provision Wi-Fi through the existing local
   dashboard. The device does not automatically inherit a computer's live
   connection.

At boot, firmware applies compile-time Wi-Fi definitions to the existing
device credentials and persists them to device storage before starting station
mode. This lets the rover use the same saved network as this Windows PC after
the firmware is flashed, without printing the password.

The project uses the official Blynk library pinned to version 1.3.2 in
`platformio.ini` and its ESP8266 TLS transport. Firmware starts NTP
synchronization asynchronously and does not attempt a TLS connection until a
plausible system time is available for certificate verification. If
`include/secrets.h` is absent or still contains the example token, Blynk stays
disabled and the firmware continues without cloud control.

## Blynk datastreams

Create integer virtual-pin datastreams with these ranges and controls:

| Virtual pin | Range | Control | Meaning |
| --- | ---: | --- | --- |
| V0 | 0–1 | Momentary button | Stop |
| V1 | 0–1 | Momentary button | Forward while pressed |
| V2 | 0–1 | Momentary button | Reverse while pressed |
| V3 | 0–1 | Momentary button | Left while pressed |
| V4 | 0–1 | Momentary button | Right while pressed |
| V5 | 0–255 | Slider | Motor PWM request; 0 also stops |
| V6 | 0–1 | Switch | 1 arm request, 0 disarm request |
| V7 | 0–1 | Momentary button | 1 latches emergency stop |
| V8 | 0–1 | Momentary button | 1 requests explicit emergency-stop release |

Configure V0–V4, V7 and V8 as **Push** buttons, which send 1 while pressed and
0 on release. A direction release requests stop. Set V5 to zero initially.
On every cloud reconnection firmware clears the movement button states and
sets the speed to zero, so a held direction is not resumed automatically. The
device refreshes the Rover link heartbeat only while the Blynk connection is
live; a cloud disconnect clears active movement through the existing link-loss
path.

## Current limits

- Firmware with no configured Blynk token cannot connect to Blynk.
- Valid Wi-Fi credentials are required; Blynk does not provide Wi-Fi
  provisioning in this integration.
- Rover commissioning remains false and the sensor, motor, pump and probe
  adapters remain null. Arm and movement commands therefore cannot energize
  hardware in this build.
- The portable safety supervisor checks a fresh distance reading on manual
  movement and stops on an obstacle within the configured threshold. Physical
  HC-SR04 acquisition is not connected yet, so obstacle stopping is not
  physically available in this firmware build.
- The proposed L298N pins and motor electrical details still need physical
  verification. See [hardware requirements](hardware_requirements.md).
- Blynk Cloud requires Internet access. The existing local dashboard remains
  available without cloud access.
