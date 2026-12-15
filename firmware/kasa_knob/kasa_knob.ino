// Kasa knob: one rotary encoder that controls a TP-Link LB110 bulb over WiFi.
//   Press            on / off
//   Turn             brighter / dimmer
//   Turn up when off comes on dim and climbs from there
// Talks straight to the bulb on the LAN. No cloud, account or extra libraries.
// Board: ESP32-C3, USB powered. Set "USB CDC On Boot: Enabled" to see logs.

#include <WiFi.h>
#include <WiFiUdp.h>
#include <esp_timer.h>
#include "config.h"
#include "secrets.h"   // copy secrets.example.h to make this
#include "kasa.h"
#include "knob.h"

static const uint32_t SEND_GAP_MS = 60;       // at most ~16 commands a second
static const uint32_t POLL_MS = 5000;         // follow changes made in the app
static const uint32_t POLL_LOST_MS = 15000;   // slower while the bulb is unreachable
static const uint32_t TCP_TIMEOUT_MS = 800;

static IPAddress bulbIp(BULB_IP);
static kasa::Light light;
static bool lightKnown = false;
static uint32_t lastSend = 0, lastPoll = 0;

// ---------- Knob: sampled every 1 ms, so no click is lost during network I/O

static KnobReader knob(HALF_STEP);
static portMUX_TYPE knobMux = portMUX_INITIALIZER_UNLOCKED;
static int pendingClicks = 0;
static int pendingPresses = 0;

static void sampleKnob(void*) {
  int click = knob.sampleEncoder(digitalRead(PIN_ENC_A), digitalRead(PIN_ENC_B));
  bool press = knob.sampleButton(digitalRead(PIN_SW));
  if (!click && !press) return;
  portENTER_CRITICAL(&knobMux);
  pendingClicks += REVERSE_KNOB ? -click : click;
  pendingPresses += press;
  portEXIT_CRITICAL(&knobMux);
}

static int takeClicks() {
  portENTER_CRITICAL(&knobMux);
  int n = pendingClicks;
  pendingClicks = 0;
  portEXIT_CRITICAL(&knobMux);
  return n;
}

static int takePresses() {
  portENTER_CRITICAL(&knobMux);
  int n = pendingPresses;
  pendingPresses = 0;
  portEXIT_CRITICAL(&knobMux);
  return n;
}

// ---------- Network

static bool readExactly(WiFiClient& c, uint8_t* buf, size_t n, uint32_t start) {
  size_t got = 0;
  while (got < n) {
    if (millis() - start > TCP_TIMEOUT_MS) return false;
    int r = c.available() ? c.read(buf + got, n - got) : 0;
    if (r > 0) got += r;
    else if (!c.connected() && !c.available()) return false;
    else delay(1);
  }
  return true;
}

static bool ask(const std::string& json, std::string& reply) {
  WiFiClient c;
  if (!c.connect(bulbIp, kasa::kPort, TCP_TIMEOUT_MS)) return false;
  c.setNoDelay(true);
  std::string msg = kasa::frame(json);
  uint32_t start = millis();
  bool ok = c.write((const uint8_t*)msg.data(), msg.size()) == msg.size();
  uint8_t h[4];
  ok = ok && readExactly(c, h, 4, start);
  if (ok) {
    uint32_t n = (uint32_t)h[0] << 24 | (uint32_t)h[1] << 16 | (uint32_t)h[2] << 8 | h[3];
    ok = n > 0 && n <= 4096;
    if (ok) {
      reply.assign(n, '\0');
      ok = readExactly(c, (uint8_t*)&reply[0], n, start);
      if (ok) reply = kasa::unscramble(reply);
    }
  }
  c.stop();
  return ok;
}

// Broadcast on the LAN and look for our bulb's MAC address.
static bool findBulb() {
  WiFiUDP udp;
  if (!udp.begin(0)) return false;
  std::string q = kasa::scramble(kasa::kGetSysinfo);
  bool found = false;
  for (int tries = 0; tries < 2 && !found; tries++) {
    udp.beginPacket(WiFi.broadcastIP(), kasa::kPort);
    udp.write((const uint8_t*)q.data(), q.size());
    udp.endPacket();
    uint32_t start = millis();
    while (!found && millis() - start < 600) {
      int size = udp.parsePacket();
      if (size <= 0) { delay(5); continue; }
      std::string r(size, '\0');
      int n = udp.read((uint8_t*)&r[0], size);
      r.resize(n > 0 ? n : 0);
      if (kasa::isBulb(kasa::unscramble(r), BULB_MAC)) {
        bulbIp = udp.remoteIP();
        found = true;
      }
    }
  }
  udp.stop();
  if (found) Serial.printf("Bulb found at %s\n", bulbIp.toString().c_str());
  return found;
}

// Send a request and update `light` from the reply. Safe to repeat, because
// every command states the result wanted rather than "toggle".
static bool talk(const std::string& json) {
  std::string reply;
  bool ok = ask(json, reply) || (findBulb() && ask(json, reply));
  ok = ok && kasa::parseLight(reply, light);
  lightKnown = ok;
  lastSend = lastPoll = millis();
  if (ok) Serial.printf("Bulb %s, %d%%\n", light.on ? "on" : "off", light.brightness);
  else {
    Serial.println("Bulb not answering");
    takeClicks();    // don't replay stale input when it comes back
    takePresses();
  }
  return ok;
}

// ---------- Main

void setup() {
  Serial.begin(115200);
  pinMode(PIN_ENC_A, INPUT_PULLUP);
  pinMode(PIN_ENC_B, INPUT_PULLUP);
  pinMode(PIN_SW, INPUT_PULLUP);

  esp_timer_create_args_t args = {};
  args.callback = sampleKnob;
  args.name = "knob";
  esp_timer_handle_t timer;
  ESP_ERROR_CHECK(esp_timer_create(&args, &timer));
  ESP_ERROR_CHECK(esp_timer_start_periodic(timer, 1000));

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  WiFi.setSleep(false);   // USB powered: trade power for quick response
#if LOW_TX_POWER
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
#endif
}

void loop() {
  static bool wasUp = false;
  bool up = WiFi.status() == WL_CONNECTED;
  if (up != wasUp) {
    wasUp = up;
    if (up) Serial.printf("WiFi up: %s\n", WiFi.localIP().toString().c_str());
    else Serial.println("WiFi down");
    if (up) talk(kasa::kGetLight);
  }
  if (!up) {
    takeClicks();
    takePresses();
    delay(20);
    return;
  }

  // Two quick presses cancel out, so only an odd count needs a command.
  // Ask the bulb first: the app may have switched it since our last poll.
  if (takePresses() % 2 && talk(kasa::kGetLight)) {
    talk(light.on ? kasa::turnOff() : kasa::turnOn());
  }

  // Clicks made while a command is in flight add up and go out together.
  if (millis() - lastSend >= SEND_GAP_MS) {
    int clicks = takeClicks();
    if (clicks && (lightKnown || talk(kasa::kGetLight))) {
      if (light.on || clicks > 0) {
        int target = stepBrightness(light.on ? light.brightness : 0, clicks, STEP_PERCENT);
        if (!light.on || target != light.brightness) talk(kasa::turnOnAt(target));
      }
    }
  }

  if (millis() - lastPoll >= (lightKnown ? POLL_MS : POLL_LOST_MS)) talk(kasa::kGetLight);
  delay(2);
}
