# kasa-smartbulb-esp32

A one-knob WiFi remote for a TP-Link Kasa LB110 smart bulb, built on an ESP32-C3. Press the knob for on/off and turn it to dim.

It talks straight to the bulb on your LAN. There is no cloud service, TP-Link login or extra Arduino library involved.

**Current version:** 2026.12.15 ([changelog](CHANGELOG.md))

## Controls

| Action | Result |
|---|---|
| Press | On/off. The bulb comes back at its own remembered level. |
| Turn | 5% per click, from 1% to 100%. Turning down never switches it off. |
| Turn up while off | Comes on dim and climbs from there. |
| Turn down while off | Nothing. |

Changes made in the Kasa app are picked up within about 5 seconds.

## What you need

- An ESP32-C3 board, such as a Seeed XIAO ESP32C3 or a C3 SuperMini
- An EC11 rotary encoder with push switch
- A small solderable breadboard and USB power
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

1. Wire the encoder: see [docs/wiring.md](docs/wiring.md).
2. In the Arduino IDE, install the "esp32 by Espressif Systems" boards package.
3. In `firmware/kasa_knob/`, copy `secrets.example.h` to `secrets.h`. Fill in your WiFi details and the bulb's IP and MAC address.
4. Open `firmware/kasa_knob/kasa_knob.ino`.
5. Select the board: "XIAO_ESP32C3", or "ESP32C3 Dev Module" for a SuperMini.
6. Set **Tools > USB CDC On Boot > Enabled**, so the serial log works.
7. Upload, then open the serial monitor at 115200.

A good start looks like this:

```
WiFi up: 192.168.1.60
Bulb on, 100%
```

No encoder yet? Touch a jumper from GPIO5 to GND. The bulb should toggle each time.

## Troubleshooting

These settings are in `firmware/kasa_knob/config.h`:

- **Knob works backwards:** set `REVERSE_KNOB` to 1, or swap A and B.
- **Two clicks per step:** set `HALF_STEP` to 1.
- **SuperMini won't join WiFi:** set `LOW_TX_POWER` to 1.

If the log says "Bulb not answering", check that the wall switch is on. The ESP32 must also be on the same network as the bulb, not a guest network.

## What has and hasn't been tested

**Tested**

- The full sketch logic, run on a Linux PC against a fake bulb: presses, dimming, bouncy contacts, a changed IP address, and bulb and WiFi outages.
- The sketch compiles without warnings for the ESP32-C3 with Arduino core 4.0.0.

**Not tested yet**

- Linking a complete image, flashing it, or running on a real ESP32-C3.
- Controlling a real bulb. The target is an LB110(US), hardware 1.0, firmware 1.8.11.
- Other Kasa bulbs, and other versions of the Arduino core.

To run the tests (needs Python 3 and g++):

```
python3 tests/run_tests.py
```

They use loopback addresses only, so they never touch a real bulb.

## Layout

- `firmware/kasa_knob/`: the Arduino sketch
- `docs/`: wiring guide
- `tests/`: PC test suite

## Security note

The original Kasa protocol has no authentication. Anyone on your LAN can control the bulb, with or without this project.

## Credits

[python-kasa](https://github.com/python-kasa/python-kasa) was the reference for the Kasa protocol. This is a separate implementation and includes none of its code.

This project is not affiliated with TP-Link.

## License

MIT. See [LICENSE](LICENSE).
