// UI toolkit for the 240x135 Cardputer-ADV display and keyboard.
//
// Conventions used by every screen:
//   ; . (or Fn+arrows)  move up/down      , /  move left/right (menus and lists only; typing screens use Fn+arrows)
//   Enter               select            Esc  back one level          Opt  home (from anywhere)
// Blocking helpers return immediately once Home was requested, so nested screens unwind on their own.
#pragma once
#include <M5Cardputer.h>

namespace ui {

constexpr int W = 240, H = 135;
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)); }

// One accent (mint). Lavender is Rizzler's own colour and also marks fictional (game) content.
constexpr uint16_t BG = rgb(13, 11, 36);       // identical to the sprite background, so the pet needs no transparency mask
constexpr uint16_t PANEL = rgb(24, 22, 56);
constexpr uint16_t LINE = rgb(54, 50, 96);
constexpr uint16_t FG = rgb(238, 234, 255);
constexpr uint16_t DIM = rgb(140, 134, 178);
constexpr uint16_t ACC = rgb(112, 246, 206);   // mint
constexpr uint16_t ACC_BG = rgb(20, 58, 66);   // selection background
constexpr uint16_t GAME = rgb(196, 160, 248);  // lavender: Rizzler / fiction
constexpr uint16_t WARN = rgb(255, 186, 84);
constexpr uint16_t BAD = rgb(255, 96, 112);
constexpr uint16_t OK = ACC;
constexpr uint16_t USER = FG;

struct Key {
  enum Type { None, Char, Enter, Back, Esc, Up, Down, Left, Right, Tab, Home } t = None;
  char c = 0;
};

// What kind of content a screen shows, drawn as a chip in the header. Real observations vs fiction must never be confused.
enum class Tag : uint8_t { None, Live, Game };

void begin();
extern M5Canvas cv;
void flush();                   // push the canvas, then re-draw any active toast on top
void snapshot(LovyanGFX &dst);  // canvas + toast composited into dst (developer-console screenshots)

// ---- keys ------------------------------------------------------------------------------------------------------------
bool pollKey(Key &k);           // raw keys (Fn+arrows arrive as Up/Down/Left/Right; plain ; . , / are characters). Opt arrives as Home.
bool pollNav(Key &k);           // like pollKey, but plain ; . , / are mapped to Up Down Left Right (menus, lists, viewers)
bool escPressed();
bool anyKey(uint32_t ms);
inline bool isBack(const Key &k) { return k.t == Key::Esc || k.t == Key::Home; }
bool homePending();             // Home was pressed and has not been consumed by the home screen yet
void clearHome();
void pressHomeButton();           // the G0 button on top of the case: unwinds every screen and asks for the welcome screen
bool welcomePending();            // G0 was pressed and the welcome screen has not been shown yet
bool takeWelcome();               // returns welcomePending() and clears it
void injectKey(const Key &k);   // developer console / tests
void service();                 // called by every key poll: dimming, focus-timer alerts, toast expiry, developer console

// ---- screen identity (developer console and tests) ---------------------------------------------------------------------
void setScreen(const char *name);
const char *screen();
void setDetail(const String &s);  // machine-readable status of the current screen (comma separated key=value), for tests
const String &detail();

// ---- text size -----------------------------------------------------------------------------------------------------------
// Body text is the built-in 6x8 font; "Large text" doubles it (12x16). All wrapping is column based.
struct Body {
  int cols, lh, scale;
};
Body body();
int bodyRows(int topY, int bottomY);

// ---- drawing -----------------------------------------------------------------------------------------------------------
void header(const char *title, Tag tag = Tag::None, const char *right = nullptr, uint16_t rightColor = DIM);
void footer(const char *hints);                  // key hints, always in the order: move, select, back, home
void clearBody();
void text(int x, int y, const String &s, uint16_t color = FG, int scale = 1);
void textRight(int xRight, int y, const String &s, uint16_t color = FG, int scale = 1);
void bar(int x, int y, int w, int h, int permille, uint16_t color);
void battery(int x, int y);                      // small icon + percent (hidden if the level is unknown)
int batteryPercent();                            // -1 if unknown
void bubble(int x, int y, int w, int rows, const String &s, uint16_t border = LINE);  // speech bubble with wrapped text

// ---- blocking helpers (all return at once if Home is pending) ---------------------------------------------------------------
using DetailFn = String (*)(int index, uint16_t &color);
int menu(const char *title, const char *const *items, int n, int start = 0, Tag tag = Tag::None, DetailFn detail = nullptr,
         const char *hints = nullptr);  // -1 on Esc/Home
bool textInput(const char *title, const char *prompt, String &value, size_t maxLen, bool mask = false, bool digitsOnly = false);
void message(const char *title, const String &body, uint16_t color = FG, Tag tag = Tag::None);
bool confirm(const char *title, const String &body, const char *yesHint = "Enter=yes  Esc=no");

// ---- non-blocking overlay ---------------------------------------------------------------------------------------------------
void toast(const String &text, uint8_t petFrame = 8, uint32_t ms = 6000);  // never captures keys; any key dismisses it
void toastClear();
bool toastActive();

// ---- sound (respects Settings) ------------------------------------------------------------------------------------------------
enum class Beep : uint8_t { Select, Back, Error, Ok, Alert };
void jingle();                                  // short victory melody, played from service(): never blocks
void beep(Beep b);
void audioBusy(bool busy);                      // the tracker owns the speaker while this is true
void applyBrightness();
void noteActivity();
bool dimmed();

}  // namespace ui
