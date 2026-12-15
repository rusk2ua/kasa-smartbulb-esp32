# Wiring

Parts: an ESP32-C3 board, an EC11 rotary encoder with push switch, and an ElectroCookie mini solderable breadboard (2" x 1.5"). Power comes from the ESP32-C3's USB connector.

## Encoder

The EC11 has three pins on one side (A, common, B) and two on the other (the switch).

| EC11 pin | ESP32-C3 | XIAO label | SuperMini label |
|---|---|---|---|
| A (outer of three) | GPIO3 | D1 | 3 |
| Common (middle of three) | GND | GND | G |
| B (other outer) | GPIO4 | D2 | 4 |
| Switch, either pin | GPIO5 | D3 | 5 |
| Switch, other pin | GND | GND | G |

The chip's internal pull-ups are used, so short wires need no resistors. These pins avoid the C3's boot-strapping pins (GPIO2, 8 and 9).

A bare EC11's pin rows and mounting tabs don't line up with a 0.1" grid. Bolt it to an enclosure panel with its own nut and run five short wires to the board.

If you use a KY-040 module instead, power its `+` pin from 3V3, never 5V. Its pull-ups would otherwise put 5V on the ESP32's pins.

## I2C expansion header

Unused for now, so a display or sensor can be added later. Four pins at 0.1" pitch, in this order:

| Pin | Signal | XIAO label | SuperMini label |
|---|---|---|---|
| 1 | GND | GND | G |
| 2 | 3V3 (VCC) | 3V3 | 3.3 |
| 3 | SDA, GPIO6 | D4 | 6 |
| 4 | SCL, GPIO7 | D5 | 7 |

Leave room for 4.7k pull-ups from SDA and SCL to 3V3. Fit them only if nothing on the bus already has pull-ups.

Check the labels against your own board before soldering, since SuperMini clones vary.
