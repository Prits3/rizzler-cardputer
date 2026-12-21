// Home screen, Rizzler's panel and the controls guide.
#include <M5Cardputer.h>

#include <math.h>
#include <string>
#include <vector>

#include "app.h"
#include "focus.h"
#include "prefs.h"
#include "rizzler.h"
#include "textutil.h"

namespace {

constexpr int PET_X = 145, PET_Y = 17;      // 64x67 window in the right column
constexpr int COL_X = 116, COL_W = 120;     // right column (pet + speech)

constexpr int N_ITEMS = 6;
const char *const ITEMS[N_ITEMS] = {"Missions", "Ask Oyster", "Tools", "Notes", "Focus", "Settings"};

String statLine1() {
  if (P.game.points) return String(P.game.points) + " pts  " + P.game.levelsDone() + "/" + dk::kLevelCount + " levels";
  return "Level 1 is waiting.";
}
String statLine2() {
  if (P.progress.focusSessions) return String("Focus blocks: ") + P.progress.focusSessions;
  return "Offline. No setup needed.";
}

void drawHome(int sel) {
  ui::setDetail(String("sel=") + sel);
  ui::cv.fillScreen(ui::BG);
  ui::header("CYBERDECK");
  for (int i = 0; i < N_ITEMS; i++) {
    int y = 18 + i * 17;
    bool s = i == sel;
    if (s) {
      ui::cv.fillRoundRect(4, y - 1, 106, 17, 3, ui::ACC_BG);
      ui::cv.fillRect(4, y + 1, 2, 13, ui::ACC);
    }
    ui::text(13, y, ITEMS[i], s ? ui::ACC : ui::FG, 2);
  }
  rizzler::draw(ui::cv, PET_X, PET_Y);
  if (rizzler::speaking()) {
    ui::bubble(COL_X, 88, COL_W, 3, rizzler::speech(), ui::GAME);
  } else {
    ui::text(COL_X + 4, 96, statLine1(), ui::DIM);
    ui::text(COL_X + 4, 108, statLine2(), ui::DIM);
  }
  ui::footer("; . move  Ent open  R Rizzler  H help");
  ui::flush();
}

}  // namespace


// ---- welcome screen ----------------------------------------------------------------------------------------------------------------
// Boot lands here, and so does the G0 button (top of the case) from any screen. Rizzler floats, the greeting types itself out,
// and any key continues to the menu. Opt still goes straight to the menu.

namespace {
void drawWelcome(uint32_t t) {
  ui::cv.fillScreen(ui::BG);
  const float ph = (float)t * (2.0f * 3.14159265f / 2400.0f);   // one float cycle every 2.4 s
  const float lift = sinf(ph);                                   // -1 (low) .. 1 (high)
  const int y = 5 - (int)lroundf(lift * 4.0f);
  // twinkling stars behind her
  static const int16_t SX[6] = {20, 52, 196, 220, 36, 208}, SY[6] = {18, 52, 22, 58, 84, 90};
  for (int i = 0; i < 6; i++) {
    float tw = sinf((float)t * 0.004f + (float)i * 1.7f);
    if (tw > 0.2f) {
      uint16_t c = tw > 0.7f ? ui::ACC : ui::GAME;
      ui::cv.drawFastHLine(SX[i] - 2, SY[i], 5, c);
      ui::cv.drawFastVLine(SX[i], SY[i] - 2, 5, c);
    }
  }
  // soft shadow: smaller and fainter when she floats up
  const int sw = 30 + (int)lroundf((1.0f - lift) * 7.0f);
  ui::cv.fillEllipse(120, 82, sw, 3, ui::ACC_BG);
  rizzler::draw(ui::cv, (240 - rizzler::PET_W) / 2, y);
  static const char GREETING[] = "Welcome to Rizzler";
  const int total = (int)sizeof(GREETING) - 1;
  int shown = t < 300 ? 0 : (int)((t - 300) / 45);
  if (shown > total) shown = total;
  String g = String(GREETING).substring(0, shown);
  ui::text(12, 90, g, ui::ACC, 2);
  if (shown == total) ui::text(66, 110, "Offline. No setup needed.", ui::DIM);
  ui::footer(shown == total ? "Any key: menu   G0: back to this screen" : "");
  ui::flush();
}
}  // namespace

void runWelcome() {
  ui::setScreen("welcome");
  ui::takeWelcome();
  ui::clearHome();
  ui::Key d;
  while (ui::pollKey(d)) {}  // drop whatever the unwinding left in the queue, so it cannot dismiss this screen at once
  const uint32_t t0 = millis();
  while (true) {
    drawWelcome(millis() - t0);
    rizzler::tick();  // advances her blink / idle frames; the full redraw above shows them
    ui::Key k;
    uint32_t frameEnd = millis() + 40;  // ~25 frames a second
    while ((int32_t)(millis() - frameEnd) < 0) {
      if (ui::pollKey(k)) {
        if (k.t == ui::Key::Home && ui::welcomePending()) {  // G0 pressed while already here: stay
          ui::takeWelcome();
          ui::clearHome();
          continue;
        }
        ui::clearHome();
        return;
      }
      delay(4);
    }
  }
}

void runHome() {
  static int sel = 0;
  ui::clearHome();
  ui::setScreen("home");
  bool dirty = true;
  uint32_t lastPaint = 0, ver = rizzler::speechVersion();
  while (true) {
    if (ui::welcomePending()) {  // the G0 button was pressed somewhere: every screen has unwound by now
      runWelcome();
      ui::clearHome();
      ui::setScreen("home");
      dirty = true;
    }
    uint32_t now = millis();
    uint32_t v = rizzler::speechVersion();
    if (v != ver) { ver = v; dirty = true; }
    bool chip = focus::chip().length() > 0;
    if (!dirty && now - lastPaint > (chip ? 1000u : 20000u)) dirty = true;  // clock chip / battery
    if (dirty) {
      drawHome(sel);
      dirty = false;
      lastPaint = millis();
    }
    if (rizzler::tick()) rizzler::blit(PET_X, PET_Y);
    rizzler::maybeChatter();
    ui::clearHome();  // Opt on the home screen is a no-op and must not leave the flag set

    ui::Key k;
    if (!ui::pollNav(k)) {
      delay(8);
      continue;
    }
    dirty = true;
    switch (k.t) {
      case ui::Key::Up: sel = sel > 0 ? sel - 1 : N_ITEMS - 1; break;
      case ui::Key::Down: sel = sel < N_ITEMS - 1 ? sel + 1 : 0; break;
      case ui::Key::Enter:
        ui::beep(ui::Beep::Select);
        switch (sel) {
          case 0: runMissions(); break;
          case 1: runChat(); break;
          case 2: runTools(); break;
          case 3: runNotes(); break;
          case 4: runFocus(); break;
          default: runSettings(); break;
        }
        ui::clearHome();
        ui::setScreen("home");
        break;
      case ui::Key::Tab:
        runRizzlerPanel();
        ui::clearHome();
        ui::setScreen("home");
        break;
      case ui::Key::Char:
        if (k.c == 'r' || k.c == 'R') { runRizzlerPanel(); ui::clearHome(); ui::setScreen("home"); }
        else if (k.c == 'h' || k.c == 'H' || k.c == '?') { runHelp(); ui::clearHome(); ui::setScreen("home"); }
        else if (k.c == 'o' || k.c == 'O') { runChat(); ui::clearHome(); ui::setScreen("home"); }
        else if (k.c == 's' || k.c == 'S') { runSettings(); ui::clearHome(); ui::setScreen("home"); }
        break;
      default: break;
    }
  }
}

// ---- controls guide --------------------------------------------------------------------------------------------------------------

void runHelp() {
  ui::setScreen("help");
  rizzler::event(dk::PetEvent::HelpOpened);
  rizzler::say(dk::Say::Help);
  // Authored to 31 columns so it fits beside Rizzler's icon. (Large text re-wraps it instead, losing the alignment.)
  static const char *TEXT =
      "MOVE    ; up    . down\n"
      "        , left  / right\n"
      "        or Fn + arrow keys\n"
      "SELECT  Enter\n"
      "BACK    Esc (the ` key)\n"
      "HOME    Opt, from any screen\n"
      "\n"
      "HOME SCREEN\n"
      "  O ask Oyster\n"
      "  R Rizzler panel\n"
      "  H this guide\n"
      "  S settings\n"
      "\n"
      "TYPING\n"
      "  Del erases. Fn + arrows move\n"
      "  the cursor.\n"
      "\n"
      "TERMINAL (missions)\n"
      "  flag FLAG{...} submits\n"
      "  hint, goals, ask Oyster\n"
      "  Tab fills in names\n"
      "  Fn+; Fn+. recall commands\n"
      "  Fn+, Fn+/ scroll output\n"
      "  Type help for commands\n"
      "\n"
      "FOCUS\n"
      "  Timers keep running on other\n"
      "  screens; the header shows\n"
      "  the time left.\n"
      "\n"
      "Missions are fiction. Tools\n"
      "show real readings.";
  auto b = ui::body();
  std::vector<std::string> lines;
  if (P.large) {
    lines = dk::wrapText(TEXT, b.cols);
  } else {
    std::string t = TEXT;
    size_t a = 0;
    while (a <= t.size()) {
      size_t n = t.find('\n', a);
      lines.push_back(t.substr(a, n == std::string::npos ? std::string::npos : n - a));
      if (n == std::string::npos) break;
      a = n + 1;
    }
  }
  int rows = ui::bodyRows(18, ui::H - 14), top = 0;
  bool dirty = true;
  uint32_t lastPet = 0;
  while (true) {
    if (dirty) {
      ui::cv.fillScreen(ui::BG);
      ui::header("CONTROLS");
      for (int i = 0; i < rows && top + i < (int)lines.size(); i++) ui::text(4, 19 + i * b.lh, lines[top + i].c_str(), ui::FG, b.scale);
      rizzler::drawSmall(ui::cv, ui::W - 38, 20, 4 + (rizzler::frame() & 3));  // curious frames
      ui::footer("; . scroll  Esc back  Opt home");
      ui::flush();
      dirty = false;
    }
    if (millis() - lastPet > 120 && rizzler::tick()) {
      lastPet = millis();
      dirty = true;
    }
    ui::Key k;
    if (!ui::pollNav(k)) { delay(8); continue; }
    if (ui::isBack(k) || k.t == ui::Key::Enter) { ui::beep(ui::Beep::Back); return; }
    if (k.t == ui::Key::Up && top > 0) { top--; dirty = true; }
    if (k.t == ui::Key::Down && top + rows < (int)lines.size()) { top++; dirty = true; }
  }
}

// ---- Rizzler panel ------------------------------------------------------------------------------------------------------------------

void runRizzlerPanel() {
  ui::setScreen("rizzler");
  rizzler::say(dk::Say::Panel, true);
  int page = 0;
  bool dirty = true;
  uint32_t ver = rizzler::speechVersion();
  static const char *const TALK[3] = {"Chatty", "Quiet", "Silent"};
  auto draw = [&]() {
    ui::cv.fillScreen(ui::BG);
    ui::header("RIZZLER", ui::Tag::None, page == 0 ? "1/2 </>" : "2/2 </>");
    rizzler::draw(ui::cv, 8, 20);
    static const char *const MOODS[4] = {"idle", "curious", "happy", "sleepy"};
    ui::text(10, 92, String("Mood: ") + MOODS[(int)rizzler::mood()], ui::GAME);
    ui::text(10, 104, String("Talk: ") + TALK[P.talk % 3], ui::DIM);
    if (page == 0) {
      auto row = [&](int i, const char *label, const String &val) {
        ui::text(84, 20 + i * 11, label, ui::DIM);
        ui::textRight(ui::W - 6, 20 + i * 11, val, ui::FG);
      };
      char best[24];
      if (P.progress.bestScore) snprintf(best, sizeof best, "%u (%c)", (unsigned)P.progress.bestScore, P.progress.bestRank);
      else snprintf(best, sizeof best, "-");
      row(0, "Flags captured", String(P.progress.casesClosed));
      row(1, "Best score", best);
      row(2, "Focus blocks", String(P.progress.focusSessions));
      row(3, "Focus time", String(P.progress.focusMinutes) + " min");
      row(4, "Notes saved", String(P.progress.notesSaved));
      row(5, "Milestones", String(P.progress.earned()) + "/" + String((int)dk::MS_COUNT));
      if (rizzler::speaking()) ui::bubble(84, 90, 152, 3, rizzler::speech(), ui::GAME);
      else ui::text(84, 98, "Enter: say something", ui::DIM);
    } else {
      for (int i = 0; i < dk::MS_COUNT; i++) {
        bool has = P.progress.has((dk::Milestone)i);
        ui::text(84, 20 + i * 14, String(has ? "[x] " : "[ ] ") + dk::milestoneName(i), has ? ui::ACC : ui::DIM);
      }
      ui::text(84, 108, "No chores. No guilt.", ui::DIM);
    }
    ui::footer("Ent talk  T chat  Esc back  Opt home");
    ui::flush();
  };
  while (true) {
    uint32_t v = rizzler::speechVersion();
    if (v != ver) { ver = v; dirty = true; }
    if (dirty) { draw(); dirty = false; }
    if (rizzler::tick()) rizzler::blit(8, 20);
    ui::Key k;
    if (!ui::pollNav(k)) { delay(8); continue; }
    if (ui::isBack(k)) { ui::beep(ui::Beep::Back); return; }
    dirty = true;
    if (k.t == ui::Key::Enter) {
      rizzler::say(dk::Say::Panel, true);
      rizzler::event(dk::PetEvent::Celebrate);
    } else if (k.t == ui::Key::Left || k.t == ui::Key::Right || k.t == ui::Key::Tab) {
      page ^= 1;
    } else if (k.t == ui::Key::Char && (k.c == 't' || k.c == 'T')) {
      P.talk = (P.talk + 1) % 3;
      prefsSave();
      rizzler::sayText(String("Chatter: ") + TALK[P.talk]);
    }
  }
}
