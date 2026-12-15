// Original TP-Link Kasa LAN protocol (port 9999): JSON, XOR-scrambled.
// Plain C++ so it can be tested on a PC.
#pragma once
#include <ctype.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <string>

namespace kasa {

static const uint16_t kPort = 9999;
static const char kGetSysinfo[] = "{\"system\":{\"get_sysinfo\":{}}}";
static const char kGetLight[] =
    "{\"smartlife.iot.smartbulb.lightingservice\":{\"get_light_state\":{}}}";

struct Light {
  bool on = false;
  int brightness = 100;  // when off: the level it will come back on at
};

inline std::string scramble(const std::string& plain) {
  std::string out = plain;
  uint8_t key = 171;
  for (char& c : out) { key ^= (uint8_t)c; c = (char)key; }
  return out;
}

inline std::string unscramble(const std::string& data) {
  std::string out = data;
  uint8_t key = 171;
  for (char& c : out) { uint8_t in = (uint8_t)c; c = (char)(in ^ key); key = in; }
  return out;
}

// TCP messages carry a 4-byte big-endian length. UDP messages do not.
inline std::string frame(const std::string& json) {
  uint32_t n = json.size();
  std::string out;
  for (int shift = 24; shift >= 0; shift -= 8) out += (char)((n >> shift) & 0xFF);
  return out + scramble(json);
}

inline std::string setLight(const char* fields) {
  return std::string("{\"smartlife.iot.smartbulb.lightingservice\":"
                     "{\"transition_light_state\":{") + fields + "}}}";
}
inline std::string turnOff() {
  return setLight("\"on_off\":0,\"transition_period\":0,\"ignore_default\":1");
}
// ignore_default 0 = come back at the bulb's own remembered level.
inline std::string turnOn() {
  return setLight("\"on_off\":1,\"transition_period\":0,\"ignore_default\":0");
}
inline std::string turnOnAt(int brightness) {
  std::string f = "\"on_off\":1,\"brightness\":" + std::to_string(brightness) +
                  ",\"transition_period\":0,\"ignore_default\":1";
  return setLight(f.c_str());
}

inline bool findInt(const std::string& json, const char* key, int& value) {
  std::string k = std::string("\"") + key + "\":";
  size_t at = json.find(k);
  if (at == std::string::npos) return false;
  const char* start = json.c_str() + at + k.size();
  char* end;
  long v = strtol(start, &end, 10);
  if (end == start) return false;
  value = (int)v;
  return true;
}

// Reads a get_light_state or transition_light_state reply. When the bulb is
// off, its only "brightness" is the one inside dft_on_state, which we want.
inline bool parseLight(const std::string& json, Light& light) {
  int err = 0, on, bri;
  if (findInt(json, "err_code", err) && err != 0) return false;
  if (!findInt(json, "on_off", on)) return false;
  light.on = on != 0;
  if (findInt(json, "brightness", bri) && bri >= 1 && bri <= 100) light.brightness = bri;
  return true;
}

// mac may be written with or without colons, in either case.
inline bool isBulb(const std::string& sysinfo, const char* mac) {
  std::string want = "\"mic_mac\":\"";
  for (const char* p = mac; *p; p++) {
    if (isxdigit((unsigned char)*p)) want += (char)toupper((unsigned char)*p);
  }
  return sysinfo.find(want + "\"") != std::string::npos;
}

}  // namespace kasa
