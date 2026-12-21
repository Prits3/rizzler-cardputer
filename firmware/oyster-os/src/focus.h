// The focus timer and stopwatch live here, not inside a screen, so they keep running (and are announced) wherever the user is.
#pragma once
#include <Arduino.h>

#include "focus_logic.h"

namespace focus {
extern dk::FocusTimer timer;
extern dk::Stopwatch watch;
int64_t nowUs();
void service();            // call often (ui::service does); fires the completion once
String chip();             // header chip: "24:10", "||12:00", "DONE" or ""
uint16_t chipColor();
void acknowledge();        // user opened the Focus screen: stop announcing
}  // namespace focus
