#include "focus.h"

#include <esp_timer.h>

#include "prefs.h"
#include "rizzler.h"
#include "ui.h"

namespace focus {

dk::FocusTimer timer;
dk::Stopwatch watch;

int64_t nowUs() { return esp_timer_get_time(); }  // 64-bit microseconds since boot: no 49-day wrap, unaffected by screen dimming

void service() {
  if (!timer.update(nowUs())) return;
  uint32_t minutes = timer.durationSec() / 60;
  uint32_t fresh = P.progress.onFocusDone(minutes);
  progressSave();
  ui::noteActivity();  // wake a dimmed screen once for the announcement; normal dimming resumes afterwards
  ui::beep(ui::Beep::Alert);
  rizzler::announceFocusDone(fresh);
}

String chip() {
  switch (timer.state()) {
    case dk::FocusTimer::State::Running: {
      char b[12];
      dk::formatClock(timer.remainingSec(nowUs()), b, sizeof b);
      return b;
    }
    case dk::FocusTimer::State::Paused: {
      char b[12];
      dk::formatClock(timer.remainingSec(nowUs()), b, sizeof b);
      return String("||") + b;
    }
    case dk::FocusTimer::State::Done: return timer.needsAck() ? "DONE" : "";
    default: return "";
  }
}

uint16_t chipColor() {
  if (timer.state() == dk::FocusTimer::State::Done) return ((millis() / 500) & 1) ? ui::WARN : ui::ACC;
  return timer.state() == dk::FocusTimer::State::Paused ? ui::WARN : ui::ACC;
}

void acknowledge() {
  if (timer.needsAck()) {
    timer.ack();
    rizzler::acknowledge();
  }
}

}  // namespace focus
