// Pins and feel. WiFi and bulb details go in secrets.h (see secrets.example.h).
#pragma once

// ---- Pins (ESP32-C3 GPIO numbers) ----
// Encoder common and the other switch pin go to GND.
#define PIN_ENC_A  3
#define PIN_ENC_B  4
#define PIN_SW     5
// All three must be GPIO2-5 (XIAO D0-D3): only those can wake the C3 from
// deep sleep.
// GPIO6 (SDA) and GPIO7 (SCL) are left free for the I2C expansion header.

// ---- Feel ----
#define STEP_PERCENT     5     // brightness change per click
#define REVERSE_KNOB     0     // 1 if clockwise dims instead of brightens
#define HALF_STEP        0     // 1 if it takes two clicks to get one step

// ---- Battery ----
#define AWAKE_SECONDS      10  // stay awake this long after the last input
#define LEASE_REUSE_HOURS  6   // reuse the last IP address this long, which
                               // makes waking faster; 0 always asks the router

// ---- Radio ----
// Set to 1 if the board won't join WiFi even with its antenna on. Some C3
// boards, mostly SuperMini clones, behave better at reduced transmit power.
#define LOW_TX_POWER     0
