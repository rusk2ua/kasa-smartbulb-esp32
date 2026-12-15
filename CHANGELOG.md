# Changelog

Versions are dates: `YYYY.MM.DD`.

## 2026.12.15

First version. Not yet run on hardware.

- ESP32-C3 firmware for one rotary encoder controlling a Kasa LB110 bulb: press for on/off, turn to dim.
- Finds the bulb again by MAC address if its IP address changes.
- WiFi and bulb details kept in `secrets.h`, which git ignores.
- PC test suite that runs the sketch against a fake bulb.
- Wiring guide, including an I2C expansion header.
