#include "ui.h"

#include <deque>
#include <vector>

#include "devconsole.h"
#include "focus.h"
#include "lights.h"
#include "prefs.h"
#include "rizzler.h"
#include "textutil.h"

namespace ui {

M5Canvas cv(&M5Cardputer.Display);
static std::deque<Key> q;
static bool home_ = false, welcome_ = false;
static char screen_[24] = "boot";
static uint32_t lastInput_ = 0;
static bool dimmed_ = false, audioBusy_ = false;

// ---- toast state (drawn straight to the panel, never into the canvas, so it can be removed without redrawing the screen) ----
struct ToastState {
  bool active = false;
  String text;
  uint8_t frame = 8;
  uint32_t until = 0;
} T;
constexpr int TX = 4, TY = H - 47, TW = W - 8, TH = 43;

void begin() {
  M5Cardputer.Display.setRotation(1);
  applyBrightness();
  cv.setColorDepth(16);
  cv.createSprite(W, H);
  cv.setFont(&fonts::Font0);
  cv.setTextSize(1);
  cv.setTextWrap(false);
  M5Cardputer.Speaker.setVolume(volumeValue());
  lastInput_ = millis();
}

// The RGB LED is powered through the backlight pin (GPIO38), so the backlight must be at 100% while it is lit; see lights.cpp.
void applyBrightness() { M5Cardputer.Display.setBrightness(lights::needsFullBacklight() ? 255 : dimmed_ ? 5 : brightnessValue()); }

void setScreen(const char *name) { strlcpy(screen_, name, sizeof screen_); }
const char *screen() { return screen_; }
static String detail_;
void setDetail(const String &s) { detail_ = s; }
const String &detail() { return detail_; }

Body body() { return P.large ? Body{19, 18, 2} : Body{38, 10, 1}; }
int bodyRows(int topY, int bottomY) { return max(1, (bottomY - topY) / body().lh); }

// ---- toast -------------------------------------------------------------------------------------------------------------------

static void drawToast(LovyanGFX &g) {
  g.fillRoundRect(TX, TY, TW, TH, 4, PANEL);
  g.drawRoundRect(TX, TY, TW, TH, 4, GAME);
  rizzler::drawSmall(g, TX + 5, TY + 5, T.frame);
  auto lines = dk::wrapText(dk::sanitizeAscii(T.text.c_str()), 30);
  g.setTextSize(1);
  g.setTextColor(FG);
  for (int i = 0; i < 4 && i < (int)lines.size(); i++) {
    g.setCursor(TX + 42, TY + 6 + i * 9);
    g.print(lines[i].c_str());
  }
}

void toast(const String &text, uint8_t petFrame, uint32_t ms) {
  T.text = text;
  T.frame = petFrame;
  T.until = millis() + ms;
  T.active = true;
  drawToast(M5Cardputer.Display);
}

void toastClear() {
  if (!T.active) return;
  T.active = false;
  M5Cardputer.Display.setClipRect(TX, TY, TW, TH);  // put back what the canvas holds under the toast
  cv.pushSprite(0, 0);
  M5Cardputer.Display.clearClipRect();
}
bool toastActive() { return T.active; }

void flush() {
  cv.pushSprite(0, 0);
  if (T.active) drawToast(M5Cardputer.Display);
}

void snapshot(LovyanGFX &dst) {
  cv.pushSprite(&dst, 0, 0);
  if (T.active) drawToast(dst);
}

// ---- sound -------------------------------------------------------------------------------------------------------------------

void audioBusy(bool b) { audioBusy_ = b; }

void beep(Beep b) {
  if (!P.sound || audioBusy_) return;
  auto &sp = M5Cardputer.Speaker;
  sp.setVolume(volumeValue());
  switch (b) {
    case Beep::Select: sp.tone(2000, 22); break;
    case Beep::Back: sp.tone(1300, 22); break;
    case Beep::Error: sp.tone(240, 140); break;
    case Beep::Ok:
      sp.tone(1568, 70, 0, true);
      sp.tone(2093, 110, 0, false);
      break;
    case Beep::Alert:
      sp.tone(1568, 140, 0, true);
      sp.tone(1976, 140, 0, false);
      sp.tone(2349, 320, 0, false);
      break;
  }
}

// Victory melody: stepped from service() with elapsed time, so it never blocks input or drawing.
namespace {
struct Note { uint16_t f, ms; };
const Note kVictory[] = {{1047, 90}, {1319, 90}, {1568, 90}, {2093, 200}, {0, 60}, {1568, 90}, {2093, 90}, {2637, 420}};
const Note *jn = nullptr;
int jc = 0, ji = 0;
uint32_t jNext = 0;
}  // namespace

void jingle() {
  if (!P.sound || audioBusy_) return;
  jn = kVictory;
  jc = (int)(sizeof kVictory / sizeof kVictory[0]);
  ji = 0;
  jNext = millis();
}

static void jingleStep() {
  if (!jn || (int32_t)(millis() - jNext) < 0) return;
  if (audioBusy_ || !P.sound) { jn = nullptr; return; }
  const Note &n = jn[ji];
  if (n.f) {
    M5Cardputer.Speaker.setVolume(volumeValue());
    M5Cardputer.Speaker.tone(n.f, n.ms, 0, true);
  }
  jNext += n.ms + 10;
  if (++ji >= jc) jn = nullptr;
}

// ---- keys ----------------------------------------------------------------------------------------------------------------------

bool dimmed() { return dimmed_; }

void noteActivity() {
  lastInput_ = millis();
  if (dimmed_) {
    dimmed_ = false;
    applyBrightness();
  }
}

void injectKey(const Key &k) {
  noteActivity();  // an injected key (developer console) counts as real input: wakes the screen and Rizzler
  rizzler::touch();
  if (k.t == Key::Home) home_ = true;
  if (q.size() < 64) q.push_back(k);
}

static void pushKey(Key::Type t, char c = 0) {
  Key k;
  k.t = t;
  k.c = c;
  if (t == Key::Home) home_ = true;
  if (q.size() < 16) q.push_back(k);
}

void pressHomeButton() {
  noteActivity();
  rizzler::touch();
  if (T.active) toastClear();
  welcome_ = true;
  pushKey(Key::Home);  // same unwinding as Opt: every screen sees homePending() and leaves (notes are saved first)
}

static void refill() {
  service();
  M5Cardputer.update();
  if (M5.BtnA.wasPressed()) pressHomeButton();  // BtnA is the G0 button on top of the case (GPIO0)
  auto &kb = M5Cardputer.Keyboard;
  if (!(kb.isChange() && kb.isPressed())) return;
  auto st = kb.keysState();
  noteActivity();
  rizzler::touch();
  if (T.active) toastClear();  // any key dismisses a toast; the key itself still reaches the screen
  if (st.opt) pushKey(Key::Home);
  if (st.esc) pushKey(Key::Esc);
  if (st.up) pushKey(Key::Up);
  if (st.down) pushKey(Key::Down);
  if (st.left) pushKey(Key::Left);
  if (st.right) pushKey(Key::Right);
  for (char ch : st.word) {
    if (ch == '`') pushKey(Key::Esc);  // the key printed "ESC" produces a backtick without Fn
    else pushKey(Key::Char, ch);
  }
  if (st.tab) pushKey(Key::Tab);
  if (st.enter) pushKey(Key::Enter);
  if (st.backspace || st.del) pushKey(Key::Back);
}

bool pollKey(Key &k) {
  if (q.empty()) refill();
  if (q.empty()) return false;
  k = q.front();
  q.pop_front();
  if (k.t != Key::None && T.active) toastClear();
  return true;
}

bool pollNav(Key &k) {
  if (!pollKey(k)) return false;
  if (k.t == Key::Char) {
    switch (k.c) {
      case ';': k.t = Key::Up; break;
      case '.': k.t = Key::Down; break;
      case ',': k.t = Key::Left; break;
      case '/': k.t = Key::Right; break;
    }
  }
  return true;
}

bool escPressed() {
  Key k;
  bool esc = false;
  while (pollKey(k))
    if (isBack(k)) esc = true;
  return esc;
}

bool anyKey(uint32_t ms) {
  uint32_t t0 = millis();
  Key k;
  do {
    if (pollKey(k)) return true;
    delay(10);
  } while (millis() - t0 < ms);
  return false;
}

bool homePending() { return home_; }
void clearHome() { home_ = false; }
bool welcomePending() { return welcome_; }
bool takeWelcome() { bool w = welcome_; welcome_ = false; return w; }

void service() {
  static bool busy = false;
  if (busy) return;
  busy = true;
  focus::service();
  uint32_t now = millis();
  if (T.active && (int32_t)(now - T.until) >= 0) toastClear();
  uint32_t dimMs = kDimMs[P.dim < 5 ? P.dim : 4];
  if (dimMs && !dimmed_ && now - lastInput_ > dimMs) {
    dimmed_ = true;
    applyBrightness();  // 5/255: dim, never off, so the screen is still readable at a glance (full while the RGB LED needs power)
  }
  jingleStep();
  lights::service();
  devc::service();
  busy = false;
}

// ---- drawing ---------------------------------------------------------------------------------------------------------------------

void text(int x, int y, const String &s, uint16_t color, int scale) {
  cv.setTextSize(scale);
  cv.setTextColor(color);
  cv.setCursor(x, y);
  cv.print(s);
  cv.setTextSize(1);
}

void textRight(int xRight, int y, const String &s, uint16_t color, int scale) {
  text(xRight - (int)s.length() * 6 * scale, y, s, color, scale);
}

void bar(int x, int y, int w, int h, int permille, uint16_t color) {
  cv.drawRoundRect(x, y, w, h, 2, LINE);
  cv.fillRect(x + 1, y + 1, w - 2, h - 2, BG);
  int fw = (w - 2) * constrain(permille, 0, 1000) / 1000;
  if (fw > 0) cv.fillRect(x + 1, y + 1, fw, h - 2, color);
}

int batteryPercent() {
  static uint32_t at = 0;
  static int cached = -1;
  if (at == 0 || millis() - at > 5000) {
    at = millis() | 1;
    int v = M5Cardputer.Power.getBatteryLevel();
    cached = (v >= 0 && v <= 100) ? v : -1;
  }
  return cached;
}

static int batteryDraw(int xRight, int y) {  // draws icon + percent ending at xRight; returns the left edge used (or xRight if unknown)
  int pct = batteryPercent();
  if (pct < 0) return xRight;
  String s = String(pct) + "%";
  int tw = (int)s.length() * 6;
  int x = xRight - tw - 19;
  uint16_t c = pct <= 10 ? BAD : pct <= 20 ? WARN : ACC;
  cv.drawRect(x, y, 15, 8, DIM);
  cv.fillRect(x + 15, y + 2, 2, 4, DIM);
  int fw = (11 * pct + 50) / 100;
  if (fw > 0) cv.fillRect(x + 2, y + 2, fw, 4, c);
  if (M5Cardputer.Power.isCharging() == m5::Power_Class::is_charging) cv.drawFastVLine(x + 7, y + 1, 6, FG);
  cv.setTextColor(pct <= 20 ? c : DIM);
  cv.setCursor(x + 19, y);
  cv.print(s);
  return x;
}

void battery(int x, int y) { batteryDraw(x, y); }

void header(const char *title, Tag tag, const char *right, uint16_t rc) {
  cv.fillRect(0, 0, W, 14, PANEL);
  cv.drawFastHLine(0, 14, W, LINE);
  text(5, 3, title, ACC);
  int x = 5 + (int)strlen(title) * 6 + 6;
  if (tag != Tag::None) {
    const char *t = tag == Tag::Live ? "LIVE" : "GAME";
    uint16_t c = tag == Tag::Live ? ACC : GAME;
    cv.fillRoundRect(x, 2, 34, 10, 2, c);
    cv.setTextColor(BG);
    cv.setCursor(x + 5, 3);
    cv.print(t);
  }
  int xr = batteryDraw(W - 4, 3);
  if (xr != W - 4) xr -= 6;
  else xr = W - 4;
  String chip = focus::chip();
  if (chip.length()) {
    textRight(xr, 3, chip, focus::chipColor());
    xr -= (int)chip.length() * 6 + 6;
  }
  if (right && *right) {
    int leftLimit = tag != Tag::None ? x + 34 + 6 : x;  // never draw over the tag chip
    if (xr - (int)strlen(right) * 6 >= leftLimit) textRight(xr, 3, right, rc);
  }
}

void footer(const char *hints) {
  cv.fillRect(0, H - 12, W, 12, PANEL);
  cv.drawFastHLine(0, H - 12, W, LINE);
  String h = hints;
  if (h.length() > 39) {  // 39 columns fit; longer hints would be clipped by the panel edge
    devc::logf("footer too long (%u): %s", (unsigned)h.length(), hints);
    h = h.substring(0, 39);
  }
  text(4, H - 9, h, DIM);
}

void clearBody() { cv.fillRect(0, 15, W, H - 15 - 12, BG); }

void bubble(int x, int y, int w, int rows, const String &s, uint16_t border) {
  int h = rows * 9 + 6;
  cv.fillRoundRect(x, y, w, h, 4, PANEL);
  cv.drawRoundRect(x, y, w, h, 4, border);
  int cols = (w - 8) / 6;
  auto lines = dk::wrapText(dk::sanitizeAscii(s.c_str()), cols);
  for (int i = 0; i < rows && i < (int)lines.size(); i++) {
    String l = lines[i].c_str();
    if (i == rows - 1 && (int)lines.size() > rows && l.length() > 3) l = l.substring(0, l.length() - 3) + "...";
    text(x + 5, y + 4 + i * 9, l, FG);
  }
}

// ---- blocking helpers ------------------------------------------------------------------------------------------------------------

static const char *kMenuHints = "; . move  Ent ok  Esc back  Opt home";

int menu(const char *title, const char *const *items, int n, int start, Tag tag, DetailFn detail, const char *hints) {
  if (home_) return -1;
  int sel = constrain(start, 0, max(0, n - 1)), top = 0;
  const bool big = n <= 6;
  const int rowH = n <= 5 ? 20 : big ? 17 : 12;
  const int y0 = 18, rows = big ? n : (H - 12 - y0) / rowH;
  bool dirty = true;
  uint32_t lastDraw = 0;
  while (true) {
    if (dirty || millis() - lastDraw > 1000) {
      if (sel < top) top = sel;
      if (sel >= top + rows) top = sel - rows + 1;
      cv.fillScreen(BG);
      header(title, tag);
      for (int i = 0; i < rows && top + i < n; i++) {
        int idx = top + i, y = y0 + i * rowH;
        bool s = idx == sel;
        if (s) {
          cv.fillRoundRect(3, y - 1, W - 6 - (n > rows ? 5 : 0), rowH - 2, 3, ACC_BG);
          cv.fillRect(3, y + 2, 2, rowH - 8, ACC);
        }
        int scale = big ? 2 : 1;
        text(11, y + (rowH - 8 * scale) / 2 - 1, items[idx], s ? ACC : FG, scale);
        if (detail) {
          uint16_t dc = DIM;
          String d = detail(idx, dc);
          int right = W - 8 - (n > rows ? 5 : 0);
          int free = (right - 8 - (11 + (int)strlen(items[idx]) * 6 * scale)) / 6;  // columns left beside the label
          if (free >= 4 && d.length()) {
            if ((int)d.length() > free) d = d.substring(0, free - 1) + "~";
            textRight(right, y + (rowH - 8) / 2 - 1, d, dc);
          }
        }
      }
      if (n > rows) {  // scroll indicator
        int th = H - 12 - y0 - 2;
        cv.fillRect(W - 4, y0, 2, th, LINE);
        int ph = max(6, th * rows / n);
        cv.fillRect(W - 4, y0 + (th - ph) * top / max(1, n - rows), 2, ph, ACC);
      }
      footer(hints ? hints : kMenuHints);
      flush();
      dirty = false;
      lastDraw = millis();
    }
    Key k;
    if (!pollNav(k)) {
      delay(10);
      continue;
    }
    if (k.t == Key::Up) { sel = sel > 0 ? sel - 1 : n - 1; dirty = true; }
    else if (k.t == Key::Down) { sel = sel < n - 1 ? sel + 1 : 0; dirty = true; }
    else if (k.t == Key::Enter) { beep(Beep::Select); return sel; }
    else if (isBack(k)) { beep(Beep::Back); return -1; }
  }
}

void message(const char *title, const String &bodyText, uint16_t color, Tag tag) {
  if (home_) return;
  Body b = body();
  auto lines = dk::wrapText(dk::sanitizeAscii(bodyText.c_str()), b.cols);
  int rows = bodyRows(18, H - 14), top = 0;
  bool dirty = true;
  while (true) {
    if (dirty) {
      cv.fillScreen(BG);
      header(title, tag);
      for (int i = 0; i < rows && top + i < (int)lines.size(); i++) text(4, 19 + i * b.lh, lines[top + i].c_str(), color, b.scale);
      footer((int)lines.size() > rows ? "; . scroll  Ent ok  Esc back  Opt home" : "Ent ok  Esc back  Opt home");
      flush();
      dirty = false;
    }
    Key k;
    if (!pollNav(k)) { delay(10); continue; }
    if (k.t == Key::Enter || isBack(k)) { beep(Beep::Back); return; }
    if (k.t == Key::Up && top > 0) { top--; dirty = true; }
    if (k.t == Key::Down && top + rows < (int)lines.size()) { top++; dirty = true; }
  }
}

bool confirm(const char *title, const String &bodyText, const char *hint) {
  if (home_) return false;
  Body b = body();
  auto lines = dk::wrapText(dk::sanitizeAscii(bodyText.c_str()), b.cols);
  cv.fillScreen(BG);
  header(title);
  int rows = bodyRows(18, H - 14);
  for (int i = 0; i < rows && i < (int)lines.size(); i++) text(4, 19 + i * b.lh, lines[i].c_str(), FG, b.scale);
  footer(hint);
  flush();
  while (true) {
    Key k;
    if (!pollKey(k)) { delay(10); continue; }
    if (k.t == Key::Enter) { beep(Beep::Select); return true; }
    if (isBack(k)) { beep(Beep::Back); return false; }
  }
}

bool textInput(const char *title, const char *prompt, String &value, size_t maxLen, bool mask, bool digitsOnly) {
  if (home_) return false;
  String v = value;
  bool dirty = true, reveal = false;  // Tab shows a masked entry so a typo can be spotted
  while (true) {
    if (dirty) {
      cv.fillScreen(BG);
      header(title);
      text(6, 22, prompt, FG);
      bool hide = mask && !reveal;
      String shown = hide ? String(std::string(v.length(), '*').c_str()) : v;
      if (shown.length() > 33) shown = "..." + shown.substring(shown.length() - 30);
      cv.fillRoundRect(4, 40, W - 8, 24, 3, PANEL);
      cv.drawRoundRect(4, 40, W - 8, 24, 3, ACC);
      text(10, 48, shown + ((millis() / 500) & 1 ? "_" : " "), hide ? WARN : FG);
      text(6, 72, String(v.length()) + "/" + String((unsigned)maxLen), DIM);
      footer(mask ? (reveal ? "Ent ok  Tab hide  Del erase  Esc cancel" : "Ent ok  Tab show  Del erase  Esc cancel") : "Ent ok  Del erase  Esc cancel  Opt home");
      flush();
      dirty = false;
    }
    Key k;
    if (!pollKey(k)) {
      static uint32_t blink = 0;
      if (millis() - blink > 500) { blink = millis(); dirty = true; }
      delay(10);
      continue;
    }
    dirty = true;
    switch (k.t) {
      case Key::Enter: value = v; beep(Beep::Select); return true;
      case Key::Esc:
      case Key::Home: beep(Beep::Back); return false;
      case Key::Back: if (v.length()) v.remove(v.length() - 1); break;
      case Key::Tab: if (mask) reveal = !reveal; break;
      case Key::Char:
        if (v.length() < maxLen && (!digitsOnly || (k.c >= '0' && k.c <= '9'))) v += k.c;
        break;
      default: break;
    }
  }
}

}  // namespace ui
