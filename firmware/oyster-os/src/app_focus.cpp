// Focus: a countdown timer and a stopwatch. Both live in focus.cpp, so they keep running while you use other screens.
#include "app.h"
#include "focus.h"
#include "prefs.h"
#include "rizzler.h"

namespace {

constexpr int PET_X = 172, PET_Y = 22;

void timerScreen() {
  ui::setScreen("focus-timer");
  focus::acknowledge();
  auto &t = focus::timer;
  bool dirty = true;
  uint32_t lastSec = 0xFFFFFFFF;
  while (true) {
    if (ui::homePending()) return;
    int64_t now = focus::nowUs();
    uint32_t rem = t.remainingSec(now);
    if (rem != lastSec) { lastSec = rem; dirty = true; }
    if (t.state() == dk::FocusTimer::State::Done) {
      static uint32_t blink = 0;
      if (millis() - blink > 500) { blink = millis(); dirty = true; }
      focus::acknowledge();  // the user is looking at it
    }
    if (dirty) {
      ui::cv.fillScreen(ui::BG);
      ui::header("FOCUS TIMER");
      char b[12];
      dk::formatClock(rem, b, sizeof b);
      auto st = t.state();
      uint16_t col = st == dk::FocusTimer::State::Done ? ui::ACC : st == dk::FocusTimer::State::Paused ? ui::WARN : ui::FG;
      ui::text(8, 28, b, col, strlen(b) > 5 ? 4 : 5);
      const char *label = st == dk::FocusTimer::State::Idle ? "READY" : st == dk::FocusTimer::State::Running ? "FOCUSING" : st == dk::FocusTimer::State::Paused ? "PAUSED" : "DONE - nice work";
      ui::text(10, 74, label, col);
      ui::bar(10, 88, 150, 9, t.progressPermille(now), ui::ACC);
      if (st == dk::FocusTimer::State::Idle || st == dk::FocusTimer::State::Done) {
        ui::text(10, 101, String("Length ") + String(t.durationSec() / 60) + " min", ui::FG);
        ui::text(10, 111, "1-4 presets  , / 1 min  ; . 5 min", ui::DIM);
      } else {
        ui::text(10, 106, "Esc leaves; it keeps running.", ui::DIM);
      }
      rizzler::draw(ui::cv, PET_X, PET_Y);
      ui::footer(st == dk::FocusTimer::State::Running ? "Ent pause  R reset  Esc back  Opt home" : "Ent start  R reset  Esc back  Opt home");
      ui::flush();
      dirty = false;
    }
    if (rizzler::tick()) rizzler::blit(PET_X, PET_Y);
    ui::Key k;
    if (!ui::pollNav(k)) { delay(10); continue; }
    if (ui::isBack(k)) { ui::beep(ui::Beep::Back); return; }
    dirty = true;
    auto st = t.state();
    bool idle = st == dk::FocusTimer::State::Idle || st == dk::FocusTimer::State::Done;
    if (k.t == ui::Key::Enter) {
      if (st == dk::FocusTimer::State::Running) t.pause(focus::nowUs());
      else {
        bool fresh = idle;
        t.start(focus::nowUs());
        if (fresh) rizzler::say(dk::Say::FocusStart);
      }
      ui::beep(ui::Beep::Select);
    } else if (k.t == ui::Key::Char && (k.c == 'r' || k.c == 'R')) {
      t.reset();
      rizzler::acknowledge();
    } else if (idle) {
      uint32_t d = t.durationSec();
      if (k.t == ui::Key::Left) t.setDuration(d > 60 ? d - 60 : 60);
      else if (k.t == ui::Key::Right) t.setDuration(d + 60);
      else if (k.t == ui::Key::Up) t.setDuration(d + 300);
      else if (k.t == ui::Key::Down) t.setDuration(d > 360 ? d - 300 : 60);
      else if (k.t == ui::Key::Char) {
        if (k.c == '1') t.setDuration(5 * 60);
        else if (k.c == '2') t.setDuration(15 * 60);
        else if (k.c == '3') t.setDuration(25 * 60);
        else if (k.c == '4') t.setDuration(50 * 60);
      }
      if (st == dk::FocusTimer::State::Done) t.reset();
    }
  }
}

void stopwatchScreen() {
  ui::setScreen("focus-stopwatch");
  auto &w = focus::watch;
  bool dirty = true;
  uint32_t lastDraw = 0;
  while (true) {
    if (ui::homePending()) return;
    if (w.running() && millis() - lastDraw > 100) dirty = true;
    if (dirty) {
      lastDraw = millis();
      ui::cv.fillScreen(ui::BG);
      ui::header("STOPWATCH");
      char b[16];
      dk::formatStopwatch(w.elapsedMs(focus::nowUs()), b, sizeof b);
      ui::text(30, 24, b, w.running() ? ui::ACC : ui::FG, 4);
      ui::text(10, 62, w.running() ? "RUNNING" : (w.elapsedMs(focus::nowUs()) ? "STOPPED" : "READY"), w.running() ? ui::ACC : ui::DIM);
      const auto &laps = w.laps();
      int shown = 0;
      for (int i = (int)laps.size() - 1; i >= 0 && shown < 4; i--, shown++) {
        char l[24];
        dk::formatStopwatch(laps[i], l, sizeof l);
        ui::text(10, 76 + shown * 11, String("Lap ") + (i + 1) + "  " + l, ui::DIM);
      }
      ui::footer("Ent go/stop  L lap  R reset  Esc back");
      ui::flush();
      dirty = false;
    }
    ui::Key k;
    if (!ui::pollNav(k)) { delay(10); continue; }
    if (ui::isBack(k)) { ui::beep(ui::Beep::Back); return; }
    dirty = true;
    if (k.t == ui::Key::Enter) {
      if (w.running()) w.stop(focus::nowUs()); else w.start(focus::nowUs());
      ui::beep(ui::Beep::Select);
    } else if (k.t == ui::Key::Char && (k.c == 'l' || k.c == 'L')) {
      if (!w.lap(focus::nowUs())) ui::beep(ui::Beep::Error);
    } else if (k.t == ui::Key::Char && (k.c == 'r' || k.c == 'R')) {
      w.reset();
    }
  }
}

}  // namespace

void runFocus() {
  int sel = 0;
  while (true) {
    ui::setScreen("focus");
    if (ui::homePending()) return;
    static const char *const items[2] = {"Timer", "Stopwatch"};
    sel = ui::menu("FOCUS", items, 2, sel, ui::Tag::None, [](int i, uint16_t &c) -> String {
      c = ui::ACC;
      if (i == 0) {
        String s = focus::chip();
        if (s.length()) return s;
        c = ui::DIM;
        return String(focus::timer.durationSec() / 60) + " min";
      }
      if (focus::watch.running()) {
        char b[16];
        dk::formatStopwatch(focus::watch.elapsedMs(focus::nowUs()), b, sizeof b);
        return b;
      }
      c = ui::DIM;
      return "";
    });
    if (sel < 0) return;
    if (sel == 0) timerScreen();
    else stopwatchScreen();
  }
}
