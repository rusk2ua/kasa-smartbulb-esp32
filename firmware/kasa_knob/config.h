// Pins and feel. WiFi and bulb details go in secrets.h (see secrets.example.h).
#pragma once

// ---- Pins (ESP32-C3 GPIO numbers) ----
// Encoder common and the other switch pin go to GND.
#define PIN_ENC_A  3
#define PIN_ENC_B  4
#define PIN_SW     5
// GPIO6 (SDA) and GPIO7 (SCL) are left free for the I2C expansion header.

// ---- Feel ----
#define STEP_PERCENT     5     // brightness change per click
#define REVERSE_KNOB     0     // 1 if clockwise dims instead of brightens
#define HALF_STEP        0     // 1 if it takes two clicks to get one step

// ---- Radio ----
// Set to 1 if a C3 SuperMini won't join WiFi. Some of those boards have a
// poor antenna match and behave better at reduced transmit power.
#define LOW_TX_POWER     0
