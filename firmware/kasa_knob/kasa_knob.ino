// Kasa knob: one rotary encoder that controls a TP-Link LB110 bulb over WiFi.
//   Press            on / off
//   Turn             brighter / dimmer
//   Turn up when off comes on dim and climbs from there
// Talks straight to the bulb on the LAN. No cloud, account or extra libraries.
// Board: Seeed XIAO ESP32C3 on a LiPo cell. It deep-sleeps between uses, and
// any press or turn wakes it. It stays awake while plugged into a computer.

#include <WiFi.h>
#include <WiFiUdp.h>
#include <esp_idf_version.h>
#include <esp_sleep.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <time.h>
#include "config.h"
#include "secrets.h"   // copy secrets.example.h to make this
#include "kasa.h"
#include "knob.h"

static const uint32_t SEND_GAP_MS = 60;       // at most ~16 commands a second
static const uint32_t POLL_MS = 5000;         // follow changes made in the app
static const uint32_t POLL_LOST_MS = 15000;   // slower while the bulb is unreachable
static const uint32_t TCP_TIMEOUT_MS = 800;
static const uint32_t AWAKE_MS = AWAKE_SECONDS * 1000UL;
static const uint32_t FAST_JOIN_MS = 2500;    // then fall back to a full scan
static const uint64_t REARM_US = 60000000ULL; // recheck a pin that is stuck low

// Kept through deep sleep, so the next wake can skip the WiFi scan and DHCP.
struct Saved {
  bool valid;
  uint8_t bssid[6];
  int32_t channel;
  uint32_t ip, gateway, mask;
  int64_t leaseAt;
  uint32_t bulb;
};
RTC_DATA_ATTR static Saved saved;

static IPAddress bulbIp(BULB_IP);
static kasa::Light light;
static bool lightKnown = false;
static uint32_t lastSend = 0, lastPoll = 0;

// ---------- Knob: sampled every 1 ms, so no click is lost during network I/O

static KnobReader knob(HALF_STEP);
static portMUX_TYPE knobMux = portMUX_INITIALIZER_UNLOCKED;
static int pendingClicks = 0;
static int pendingPresses = 0;
static volatile uint32_t lastInput = 0;
static esp_timer_handle_t knobTimer;

static void sampleKnob(void*) {
  int click = knob.sampleEncoder(digitalRead(PIN_ENC_A), digitalRead(PIN_ENC_B));
  bool press = knob.sampleButton(digitalRead(PIN_SW));
  if (!click && !press) return;
  lastInput = millis();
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
        saved.bulb = (uint32_t)bulbIp;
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
    saved.valid = false;   // the saved address may be the problem
    takeClicks();          // don't replay stale input when it comes back
    takePresses();
  }
  return ok;
}

// ---------- WiFi

static bool fastJoin = false;   // joining with saved details
static bool usedDhcp = true;
static uint32_t joinStart = 0;

static void joinWifi(bool fast) {
  fastJoin = fast;
  usedDhcp = true;
  joinStart = millis();
  if (fast) {
    int64_t age = (int64_t)time(nullptr) - saved.leaseAt;
    if (age >= 0 && age < LEASE_REUSE_HOURS * 3600LL) {
      WiFi.config(IPAddress(saved.ip), IPAddress(saved.gateway), IPAddress(saved.mask));
      usedDhcp = false;
    }
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD, saved.channel, saved.bssid);
  } else {
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  }
}

static void saveWifi() {
  memcpy(saved.bssid, WiFi.BSSID(), 6);
  saved.channel = WiFi.channel();
  saved.ip = (uint32_t)WiFi.localIP();
  saved.gateway = (uint32_t)WiFi.gatewayIP();
  saved.mask = (uint32_t)WiFi.subnetMask();
  if (usedDhcp) saved.leaseAt = time(nullptr);
  saved.valid = true;
}

// ---------- Sleep

// True when plugged into a computer. A plain charger doesn't count.
static bool usbHost() {
#if ARDUINO_USB_MODE && ARDUINO_USB_CDC_ON_BOOT
  return Serial.isPlugged();
#else
  return false;
#endif
}

static void goToSleep() {
  Serial.println("Sleeping");
  if (knobTimer) esp_timer_stop(knobTimer);
  WiFi.mode(WIFI_OFF);

  // Wake when any of these goes low. Leave out a pin that is low already (knob
  // between clicks, or button held), or the chip would wake again at once.
  uint64_t wakePins = 0;
  int armed = 0;
  for (int pin : {PIN_ENC_A, PIN_ENC_B, PIN_SW}) {
    if (digitalRead(pin)) { wakePins |= 1ULL << pin; armed++; }
  }
  if (armed < 3) esp_sleep_enable_timer_wakeup(REARM_US);
  if (wakePins) {
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(6, 0, 0)
    esp_sleep_enable_gpio_wakeup_on_hp_periph_powerdown(wakePins, ESP_GPIO_WAKEUP_GPIO_LOW);
#else
    esp_deep_sleep_enable_gpio_wakeup(wakePins, ESP_GPIO_WAKEUP_GPIO_LOW);
#endif
  }
  esp_deep_sleep_start();
}

// ---------- Main

void setup() {
  uint64_t wokeBy = esp_sleep_get_gpio_wakeup_status();
  bool fromSleep = esp_reset_reason() == ESP_RST_DEEPSLEEP;

  Serial.begin(115200);
#if ARDUINO_USB_MODE && ARDUINO_USB_CDC_ON_BOOT
  Serial.setTxTimeoutMs(0);   // never wait for a serial monitor
#endif
  pinMode(PIN_ENC_A, INPUT_PULLUP);
  pinMode(PIN_ENC_B, INPUT_PULLUP);
  pinMode(PIN_SW, INPUT_PULLUP);
  delay(1);

  // Timer wake: only here to arm a pin that was low last time.
  if (fromSleep && !wokeBy) goToSleep();

  // The press or click that woke us happened before we were running.
  // Count it now, using which pin went low first to tell the direction.
  bool byA = wokeBy >> PIN_ENC_A & 1, byB = wokeBy >> PIN_ENC_B & 1;
  bool byPress = wokeBy >> PIN_SW & 1;
  int click = byPress || byA == byB ? 0 : byA ? 1 : -1;
  pendingPresses = byPress;
  pendingClicks = REVERSE_KNOB ? -click : click;
  knob.begin(digitalRead(PIN_ENC_A), digitalRead(PIN_ENC_B), digitalRead(PIN_SW), click != 0);
  lastInput = millis();

  esp_timer_create_args_t args = {};
  args.callback = sampleKnob;
  args.name = "knob";
  ESP_ERROR_CHECK(esp_timer_create(&args, &knobTimer));
  ESP_ERROR_CHECK(esp_timer_start_periodic(knobTimer, 1000));

  if (saved.bulb) bulbIp = IPAddress(saved.bulb);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  joinWifi(saved.valid);
  WiFi.setSleep(false);   // quick replies matter more in a 10 second session
#if LOW_TX_POWER
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
#endif
}

void loop() {
  static bool wasUp = false;
  static bool justUp = false;
  bool idle = millis() - lastInput >= AWAKE_MS;
  if (idle && !usbHost()) goToSleep();

  bool up = WiFi.status() == WL_CONNECTED;
  if (up != wasUp) {
    wasUp = up;
    if (up) {
      Serial.printf("WiFi up: %s after %u ms\n", WiFi.localIP().toString().c_str(),
                    (unsigned)(millis() - joinStart));
      saveWifi();
      fastJoin = false;
      justUp = true;
      lightKnown = false;
      lastPoll = millis() - POLL_LOST_MS;   // ask for the bulb's state soon
    } else {
      Serial.println("WiFi down");
    }
  }
  if (!up) {
    if (fastJoin && millis() - joinStart > FAST_JOIN_MS) {
      Serial.println("Quick join failed, scanning");
      saved.valid = false;
      WiFi.disconnect();
      WiFi.config(IPAddress(), IPAddress(), IPAddress());   // back to DHCP
      joinWifi(false);
    }
    if (idle) {   // too old to act on
      takeClicks();
      takePresses();
    }
    delay(5);
    return;
  }

  // Two quick presses cancel out, so only an odd count needs a command. While
  // WiFi was joining there was no response to see, so extra presses were just
  // impatience: count them as one.
  // Ask the bulb first: the app may have switched it since our last poll.
  int presses = takePresses();
  bool toggle = justUp ? presses > 0 : presses % 2;
  justUp = false;
  if (toggle && talk(kasa::kGetLight)) {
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
