// Runs the real sketch on a PC. run_tests.py drives it over stdin.
// The parent process plays the hardware: pins, WiFi and the sleep controller.
// Each boot or wake is a fresh child process, so ordinary variables are lost
// in deep sleep and only RTC memory survives, as on the real chip.
#include <sys/mman.h>
#include <sys/wait.h>
#include <atomic>
#include <cassert>
#include <cstring>
#include <iostream>
#include "WiFi.h"
Hw* hw;
#include "kasa_knob.ino"

static_assert(sizeof(Saved) <= sizeof(Hw::rtc), "grow Hw::rtc");

[[noreturn]] void esp_deep_sleep_start() {
  memcpy(hw->rtc, &saved, sizeof saved);
  _exit(0);
}

static void supervise() {
  for (;;) {
    hw->armed = 0;
    hw->rearm = 0;
    hw->boots++;
    hw->asleep = false;
    pid_t child = fork();
    if (!child) {
      memcpy(&saved, hw->rtc, sizeof saved);
      usleep(150000);   // boot time
      setup();
      for (;;) loop();
    }
    waitpid(child, nullptr, 0);
    hw->asleep = true;
    hw->fromSleep = true;
    for (int us = 0;; us += 100) {
      hw->wokeBy = 0;
      for (int p = 0; p < 32; p++)
        if (hw->armed >> p & 1 && !hw->pins[p]) hw->wokeBy |= 1ULL << p;
      if (hw->wokeBy) break;
      if (hw->rearm && us > 1000000) break;   // 60 s timer, sped up
      usleep(100);
    }
  }
}

// One click is four contact changes, each with bounce. dir > 0 is brighter.
static void turn(int dir, int n, int us) {
  const int up[4][2] = {{0, 1}, {0, 0}, {1, 0}, {1, 1}};
  const int down[4][2] = {{1, 0}, {0, 0}, {0, 1}, {1, 1}};
  while (n--) {
    for (int i = 0; i < 4; i++) {
      const int* s = dir > 0 ? up[i] : down[i];
      int a = hw->pins[PIN_ENC_A], b = hw->pins[PIN_ENC_B];
      for (int k = 0; k < 2; k++) {
        hw->pins[PIN_ENC_A] = s[0]; hw->pins[PIN_ENC_B] = s[1]; usleep(300);
        hw->pins[PIN_ENC_A] = a; hw->pins[PIN_ENC_B] = b; usleep(300);
      }
      hw->pins[PIN_ENC_A] = s[0]; hw->pins[PIN_ENC_B] = s[1];
      usleep(us);
    }
  }
}

static void press(int holdMs) {
  auto& p = hw->pins[PIN_SW];
  for (int k = 0; k < 4; k++) { p = 0; usleep(1500); p = 1; usleep(1500); }
  p = 0;
  usleep(holdMs * 1000);
  for (int k = 0; k < 4; k++) { p = 1; usleep(1500); p = 0; usleep(1500); }
  p = 1;
  usleep(40000);
}

int main() {
  assert(stepBrightness(100, -1, 5) == 95);
  assert(stepBrightness(5, -1, 5) == 1);
  assert(stepBrightness(1, 1, 5) == 5);
  assert(stepBrightness(73, 1, 5) == 75);
  assert(stepBrightness(73, -1, 5) == 70);
  assert(stepBrightness(98, 4, 5) == 100);
  assert(kasa::isBulb("{\"mic_mac\":\"0011AABBCCDD\"}", "00:11:aa:bb:cc:dd"));
  assert(!kasa::isBulb("{\"mic_mac\":\"0011AABBCCDE\"}", "00:11:aa:bb:cc:dd"));

  hw = (Hw*)mmap(nullptr, sizeof(Hw), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  for (auto& p : hw->pins) p = 1;
  hw->wifi = hw->usb = true;
  pid_t super = fork();
  if (!super) { setpgid(0, 0); supervise(); }

  std::string c;
  int n;
  while (std::cin >> c) {
    if (c == "wifi") { std::cin >> n; hw->wifi = n; }
    if (c == "usb") { std::cin >> n; hw->usb = n; }
    if (c == "turn") { std::cin >> n; turn(n, abs(n), 4000); }
    if (c == "slowturn") { std::cin >> n; turn(n, abs(n), 90000); }
    if (c == "press") press(80);
    if (c == "hold") { std::cin >> n; press(n); }
    if (c == "pin") { int p; std::cin >> p >> n; hw->pins[p] = n; }
    if (c == "ap") { std::cin >> n; ((Saved*)hw->rtc)->bssid[5] = n; }
    if (c == "wait") { std::cin >> n; usleep(n * 1000); }
    if (c == "state") printf("STATE %d %d\n", (int)hw->asleep, (int)hw->boots);
    puts("ACK");
    fflush(stdout);
  }
  kill(-super, SIGKILL);
}
