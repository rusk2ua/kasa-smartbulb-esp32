# Wiring

For a Seeed XIAO ESP32C3, a bare EC11 encoder, a single LiPo cell and an ElectroCookie mini solderable breadboard.

## Parts

- Seeed XIAO ESP32C3 with its U.FL antenna
- EC11 rotary encoder with push switch
- 3 x 100k resistors (encoder pull-ups)
- Protected 3.7 V single-cell LiPo, 500 to 1200 mAh
- Small slide switch for the battery lead
- 4-pin 0.1" header for I2C
- Optional: 2 x 4.7k resistors (I2C pull-ups)

## XIAO pins

Seen from the top with the USB connector at the top:

| Left side | Right side |
|---|---|
| D0 (GPIO2) | 5V, marked VUSB |
| **D1 (GPIO3): encoder A** | **GND** |
| **D2 (GPIO4): encoder B** | **3V3** |
| **D3 (GPIO5): switch** | D10 |
| **D4 (GPIO6): SDA** | D9 |
| **D5 (GPIO7): SCL** | D8 |
| D6 | D7 |

The encoder has to stay on D0 to D3. Those are the only pins that can wake this board from deep sleep.

## Encoder

The EC11 has three pins on one side (A, common, B) and two on the other (the switch).

| EC11 pin | Goes to |
|---|---|
| A (outer of three) | D1, plus 100k to 3V3 |
| Common (middle of three) | GND |
| B (other outer) | D2, plus 100k to 3V3 |
| Switch, either pin | D3, plus 100k to 3V3 |
| Switch, other pin | GND |

Espressif recommends external pull-ups when a low level wakes the chip. They draw no current while the knob rests with its contacts open.

Bolt the encoder to the enclosure with its own nut and run five short wires to the board. Its pins and tabs don't line up with a 0.1" grid.

## Battery

**Check polarity with a meter first.** LiPo lead colors and connector wiring are not standardized, and reversed polarity can destroy the board.

The battery pads are on the underside of the XIAO. With the USB connector at the top, the upper pad is **-** and the lower pad is **+**. Both are marked.

1. Solder two wires to the pads before mounting the XIAO, because the board covers them afterwards.
2. Run **-** straight to the battery connector.
3. Run **+** through the slide switch to the battery connector.
4. Connect the battery last, after checking for shorts. Never solder to the pads with the battery connected.

**Charging:** plug in USB-C with the slide switch **on**. With it off, the battery is disconnected and won't charge. The XIAO charges at up to 380 mA, so use a cell of at least 400 mAh.

**Cell:** buy one with a built-in protection circuit. The firmware doesn't measure battery voltage, so the cell's own cutoff is what prevents over-discharge. Don't let screw tips, solder points or the encoder body press on the pouch.

## Antenna

The antenna must be plugged in or WiFi range will be very poor. Stick it to the inside of the plastic box, away from the battery and encoder.

## I2C expansion header

Unused for now, so a display or sensor can be added later. Pin order: GND, 3V3, SDA (D4), SCL (D5). Fit the 4.7k pull-ups only if nothing on the bus already has them. Anything connected here stays powered during sleep and shortens battery life.

## Breadboard layout

This assumes the usual mini-breadboard pattern: at least 16 numbered columns, with holes a-e joined in each column, a gap, and holes f-j joined. **Check your board with a continuity meter first.** If it differs, the connections above still apply.

Place the XIAO component side up, with USB at column 1 and facing off the end of the board:

- D0 to D6 in **c1 to c7**
- VUSB, GND, 3V3, D10, D9, D8, D7 in **g1 to g7**

| From | To | Purpose |
|---|---|---|
| b2 | b14 | D1 to encoder A |
| b3 | b15 | D2 to encoder B |
| b4 | b16 | D3 to switch |
| j3 | j14 | 3V3 to pull-ups |
| i14 | i15 | 3V3 link |
| h15 | h16 | 3V3 link |
| d14 | g14 | 100k resistor |
| d15 | g15 | 100k resistor |
| d16 | g16 | 100k resistor |
| h2 | e9 | GND to I2C header |
| h3 | e10 | 3V3 to I2C header |
| b5 | b11 | SDA to I2C header |
| b6 | b12 | SCL to I2C header |
| c10 | c11 | Optional 4.7k, SDA pull-up |
| d10 | d12 | Optional 4.7k, SCL pull-up |

Off-board wires:

| Hole | Goes to |
|---|---|
| a14 | Encoder A |
| a15 | Encoder B |
| a16 | Encoder switch |
| i2 | Encoder common |
| j2 | Encoder switch, other pin |
| a9 to a12 | I2C header: GND, 3V3, SDA, SCL |

Before connecting the battery, check that there is no short between 3V3 and GND.
