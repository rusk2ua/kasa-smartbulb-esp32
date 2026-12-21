# kasa-smartbulb-esp32

A one-knob WiFi remote for a TP-Link Kasa LB110 smart bulb, built on a battery-powered Seeed XIAO ESP32C3. Press the knob for on/off and turn it to dim.

It talks straight to the bulb on your LAN. There is no cloud service, TP-Link login or extra Arduino library involved.

**Current version:** 2026.12.21 ([changelog](CHANGELOG.md))

## Controls

| Action | Result |
|---|---|
| Press | On/off. The bulb comes back at its own remembered level. |
| Turn | 5% per click, from 1% to 100%. Turning down never switches it off. |
| Turn up while off | Comes on dim and climbs from there. |
| Turn down while off | Nothing. |

Any press or turn also wakes it from sleep, and that first press or click counts. Changes made in the Kasa app are picked up on wake.

## Battery and sleep

The knob deep-sleeps 10 seconds after the last input. On wake it reuses its saved WiFi details to reconnect faster. Expect a short delay on the first action, then quick response while it's awake.

Estimated life at 10 uses a day, from Seeed's figures of 75 mA active and 44 uA asleep, with 80% of the cell usable:

| Cell | Estimate |
|---|---|
| 500 mAh | about 4 months |
| 1000 mAh | about 8 months |

It charges from USB-C. Plugged into a computer it stays awake, so you can upload and read the log. On a plain charger it still sleeps.

To help it wake quickly, reserve an IP address for it in your router. It reuses its last address for up to 6 hours without asking the router, and a reservation makes sure nothing else gets that address.

## What you need

- A Seeed XIAO ESP32C3 with its antenna
- An EC11 rotary encoder with push switch
- A protected 3.7 V LiPo cell, 500 to 1200 mAh, and a slide switch
- Three 100k resistors and a small solderable breadboard
- A Kasa bulb that uses the original local protocol on port 9999

Newer Kasa hardware, and all Tapo devices, use an encrypted protocol that this firmware does not support. To check yours:

```
python3 -m venv .venv
source .venv/bin/activate
pip install python-kasa
kasa discover
```

Look for `Port: 9999`, and note the bulb's IP and MAC address.

## Build and flash

1. Wire the encoder and battery: see [docs/wiring.md](docs/wiring.md).
2. In the Arduino IDE, install the "esp32 by Espressif Systems" boards package.
3. In `firmware/kasa_knob/`, copy `secrets.example.h` to `secrets.h`. Fill in your WiFi details and the bulb's IP and MAC address.
4. Open `firmware/kasa_knob/kasa_knob.ino`.
5. Select the board "XIAO_ESP32C3".
6. Check that **Tools > USB CDC On Boot** is **Enabled**. The serial log and staying awake on USB both need it.
7. Upload, then open the serial monitor at 115200.

A good start looks like this:

```
WiFi up: 192.168.1.60 after 1500 ms
Bulb on, 100%
```

No encoder yet? Touch a jumper from D3 to GND. The bulb should toggle each time.

## Troubleshooting

**No serial port, or the upload fails:** the board is probably asleep. Press the knob while it's plugged in and it will stay awake. If that fails, hold the B (boot) button, plug in USB, then release it.

These settings are in `firmware/kasa_knob/config.h`:

- **Knob works backwards:** set `REVERSE_KNOB` to 1, or swap A and B.
- **Two clicks per step:** set `HALF_STEP` to 1.
- **Won't join WiFi, even with the antenna on:** set `LOW_TX_POWER` to 1.

If the log says "Bulb not answering", check that the wall switch is on. The ESP32 must also be on the same network as the bulb, not a guest network.

## What has and hasn't been tested

**Tested**

- The full sketch logic, run on a Linux PC against a fake bulb: presses, dimming, bouncy contacts, sleep and wake, a changed IP address or access point, and bulb and WiFi outages.
- On a real XIAO ESP32C3 over USB, with Arduino core 3.3.12: builds, flashes, joins WiFi, and reads and switches a real Kasa bulb. The first WiFi join took 3.8 seconds.
- On a plain USB charger: after being left to sleep, a touch from D3 to GND switched the bulb in under a second (timed by hand).
- The sketch also compiles without errors with Arduino core 4.0.0, but has not been run with it.

**Not tested yet**

- The encoder itself, and dimming a real bulb with it.
- Running from a LiPo cell, sleep current and battery life.
- The breadboard layout, which is checked by script against the schematic but not yet built.

To run the tests (needs Python 3 and g++):

```
python3 tests/run_tests.py
```

They use loopback addresses only, so they never touch a real bulb.

## Layout

- `firmware/kasa_knob/`: the Arduino sketch
- `docs/`: wiring guide, schematic and board layout
- `tools/`: `draw_docs.py`, which draws and checks the schematic and board layout
- `tests/`: PC test suite

## Security note

The original Kasa protocol has no authentication. Anyone on your LAN can control the bulb, with or without this project.

## Credits

[python-kasa](https://github.com/python-kasa/python-kasa) was the reference for the Kasa protocol. This is a separate implementation and includes none of its code.

This project is not affiliated with TP-Link.

## License

MIT. See [LICENSE](LICENSE).
