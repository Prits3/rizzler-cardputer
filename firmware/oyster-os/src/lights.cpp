#include "lights.h"

#include <M5Cardputer.h>
#include <math.h>

#include "prefs.h"
#include "ui.h"

namespace lights {

namespace {
bool ok_ = false, active_ = false, tried_ = false;
uint8_t prevR = 0, prevG = 0, prevB = 0;  // what this firmware last asked the LED to show (the LED cannot be read back)
uint32_t start_ = 0, lastStep_ = 0, shows_ = 0;
constexpr uint32_t kDurationMs = 4500, kStepMs = 20, kSettleMs = 40;  // after the backlight goes to full, give the LED's supply switch a moment
constexpr uint8_t kBrightness = 130;  // 0..255 scale applied by the driver; bright enough to see through a case, gentle on the battery

void hsv(float h, float s, float v, uint8_t &r, uint8_t &g, uint8_t &b) {
  h = fmodf(h, 360.0f);
  float c = v * s, x = c * (1 - fabsf(fmodf(h / 60.0f, 2) - 1)), m = v - c, rr, gg, bb;
  if (h < 60) { rr = c; gg = x; bb = 0; }
  else if (h < 120) { rr = x; gg = c; bb = 0; }
  else if (h < 180) { rr = 0; gg = c; bb = x; }
  else if (h < 240) { rr = 0; gg = x; bb = c; }
  else if (h < 300) { rr = x; gg = 0; bb = c; }
  else { rr = c; gg = 0; bb = x; }
  r = (uint8_t)((rr + m) * 255.0f + 0.5f);
  g = (uint8_t)((gg + m) * 255.0f + 0.5f);
  b = (uint8_t)((bb + m) * 255.0f + 0.5f);
}
}  // namespace

constexpr int kLedPin = 21;  // M5Unified pin table: board_M5CardputerADV -> RGBLED GPIO21 (one pixel, WS2812 style)

// M5Unified 0.2.29 defines its LED setup but never calls it, so M5.Led is never enabled. We drive the pixel with the Arduino core's
// neopixelWrite instead. Brightness is scaled here. The colour order is whatever the core assumes (GRB); not verified on this unit.
void write(uint8_t r, uint8_t g, uint8_t b) {
  neopixelWrite(kLedPin, (uint8_t)((r * kBrightness) / 255), (uint8_t)((g * kBrightness) / 255), (uint8_t)((b * kBrightness) / 255));
}

void begin() {
  tried_ = true;
  auto board = M5.getBoard();
  ok_ = board == m5::board_t::board_M5CardputerADV || board == m5::board_t::board_M5Cardputer;
  if (!ok_) return;
  write(prevR, prevG, prevB);  // known state: off
}

bool available() { return ok_; }
bool active() { return active_; }

// M5Stack: on the Cardputer-ADV the RGB LED's supply switch is controlled by GPIO38, which is also the display backlight, and GPIO38 must be HIGH
// before the LED is controlled. M5GFX drives that pin with PWM at the user's brightness (level 3 = 95/255 = 37% on), so the LED would lose power
// between and during data frames. At brightness 255 the PWM duty is 100%, a steady high. ui::applyBrightness() asks us (see ui.cpp).
bool needsFullBacklight() { return ok_ && (active_ || prevR || prevG || prevB); }

void set(uint8_t r, uint8_t g, uint8_t b) {
  if (!ok_) return;
  prevR = r;
  prevG = g;
  prevB = b;
  ui::applyBrightness();  // full backlight while a steady colour is on (and back to normal when it is switched off)
  if (needsFullBacklight()) delay(kSettleMs);
  if (!active_) write(r, g, b);
}

void celebrate(bool force) {
  if (!ok_ || (!P.lights && !force)) return;
  active_ = true;
  start_ = millis() + kSettleMs;
  lastStep_ = 0;
  ui::applyBrightness();  // backlight to 100%: that is what powers the LED
  shows_++;
}

void service() {
  if (!active_) return;
  uint32_t now = millis();
  if ((int32_t)(now - start_) < 0) return;  // still settling after the backlight change
  uint32_t t = now - start_;
  if (t >= kDurationMs) {
    write(prevR, prevG, prevB);  // restore the steady colour (off) while the supply is still on
    active_ = false;
    ui::applyBrightness();       // back to the saved (or dimmed) brightness unless a steady colour needs full power
    return;
  }
  if (now - lastStep_ < kStepMs) return;
  lastStep_ = now;
  float ft = (float)t;
  float hue = ft * (720.0f / kDurationMs);                       // two full trips round the colour wheel
  float env = ft < 350 ? ft / 350.0f : (ft > kDurationMs - 900 ? (kDurationMs - ft) / 900.0f : 1.0f);  // soft in, soft out
  float pulse = 0.72f + 0.28f * sinf(ft * (2.0f * 3.14159265f / 650.0f));
  float v = env * pulse;
  v *= v;  // gamma: even steps look smooth to the eye
  uint8_t r, g, b;
  hsv(hue, 1.0f, v, r, g, b);
  write(r, g, b);
}

const char *status() {
  if (!tried_) return "not started";
  if (!ok_) return "none (board is not a Cardputer)";
  return P.lights ? (active_ ? "RGB LED on (show running)" : "RGB LED GPIO21 ready") : "RGB LED GPIO21 ready (shows off in Settings)";
}

}  // namespace lights
