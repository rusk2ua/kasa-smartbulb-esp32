// Copy this file to secrets.h in the same folder and fill it in.
// secrets.h is in .gitignore, so it stays out of the repo.
#pragma once

#define WIFI_SSID      "your-ssid"          // 2.4 GHz network
#define WIFI_PASSWORD  "your-password"

// Both values are in the output of "kasa discover" (python-kasa).
// BULB_IP is tried first. If it stops answering, the knob broadcasts on the
// LAN and finds the bulb again by BULB_MAC, so a new DHCP address is OK.
// Note the commas in the IP address.
#define BULB_IP   192, 168, 1, 50
#define BULB_MAC  "00:11:22:33:44:55"
