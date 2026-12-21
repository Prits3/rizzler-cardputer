// Developer console on the USB serial port (115200, the same port used for flashing). It exists so the firmware can be driven and
// inspected from a computer without touching the keyboard: inject keys, read the current screen name, and capture the screen
// buffer as an image. It is read-only apart from key injection, and it is the only thing the USB port is used for at runtime.
//   help | state | key <up|down|left|right|enter|esc|back|tab|home> [n] | type <text> | shot
#pragma once
#include <Arduino.h>

namespace devc {
void begin();
void service();                       // called from ui::service()
void logf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));  // never blocks if no host is reading
}  // namespace devc
