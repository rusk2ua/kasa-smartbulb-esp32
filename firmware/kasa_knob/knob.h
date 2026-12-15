// Encoder, button and brightness logic. Plain C++ so it can be tested on a PC.
#pragma once
#include <stdint.h>

// Call sample() every 1 ms.
class KnobReader {
 public:
  explicit KnobReader(bool halfStep) : half_(halfStep) {}

  // Starting pin levels after power-up or wake. If the turn that woke the chip
  // has already been counted, pass skipTurn so the rest of it isn't.
  void begin(bool a, bool b, bool button, bool skipTurn) {
    ab_ = (a ? 2 : 0) | (b ? 1 : 0);
    down_ = !button;
    skip_ = skipTurn && ab_ != 3;
  }

  // a, b: pin levels. Returns -1, 0 or +1 clicks.
  int sampleEncoder(bool a, bool b) {
    // Index is (previous AB << 2) | current AB. Impossible jumps score 0.
    static const int8_t kStep[16] = {0, -1, 1, 0, 1, 0, 0, -1,
                                     -1, 0, 0, 1, 0, 1, -1, 0};
    uint8_t now = (a ? 2 : 0) | (b ? 1 : 0);
    if (now == ab_) return 0;
    acc_ += kStep[(ab_ << 2) | now];
    ab_ = now;
    // Only count when the knob settles in a detent, so contact bounce and
    // half-turned wobble cancel out.
    bool atDetent = now == 3 || (half_ && now == 0);
    if (!atDetent) return 0;
    if (skip_) { skip_ = false; acc_ = 0; return 0; }
    int need = half_ ? 1 : 2;
    int click = acc_ >= need ? 1 : acc_ <= -need ? -1 : 0;
    acc_ = 0;
    return click;
  }

  // Returns true once per press, after 15 ms of steady contact.
  bool sampleButton(bool level) {
    bool down = !level;
    if (down == down_) { count_ = 0; return false; }
    if (++count_ < 15) return false;
    count_ = 0;
    down_ = down;
    return down_;
  }

 private:
  bool half_;
  bool skip_ = false;
  uint8_t ab_ = 3;
  int acc_ = 0;
  bool down_ = false;
  int count_ = 0;
};

// New brightness after some clicks, landing on multiples of step, 1..100 %.
inline int stepBrightness(int now, int clicks, int step) {
  int base = clicks > 0 ? now / step : (now + step - 1) / step;
  int next = (base + clicks) * step;
  return next < 1 ? 1 : next > 100 ? 100 : next;
}
