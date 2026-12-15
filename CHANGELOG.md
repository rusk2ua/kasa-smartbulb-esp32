# Changelog

Versions are dates: `YYYY.MM.DD`.

## 2026.12.15.1

Battery version for the Seeed XIAO ESP32C3. Runs on a real board over USB; see the README for what is still untested.

- Deep-sleeps 10 seconds after the last input. Any press or turn wakes it, and that input counts.
- Reconnects faster on wake by reusing the access point, channel and IP address.
- Stays awake while plugged into a computer.
- Input made while WiFi is joining is now kept instead of dropped.
- Wiring guide rewritten for the XIAO, LiPo cell and ElectroCookie mini, with external pull-ups for reliable wake.
- Tests now cover sleep, wake and WiFi rejoin.

## 2026.12.15

First version. Not yet run on hardware.

- ESP32-C3 firmware for one rotary encoder controlling a Kasa LB110 bulb: press for on/off, turn to dim.
- Finds the bulb again by MAC address if its IP address changes.
- WiFi and bulb details kept in `secrets.h`, which git ignores.
- PC test suite that runs the sketch against a fake bulb.
- Wiring guide, including an I2C expansion header.
