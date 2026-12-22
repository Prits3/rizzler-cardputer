// The Cardputer-ADV's single RGB LED (driver: M5Unified LED_Strip on GPIO 21, one pixel). Used only for the victory show.
// Everything is non-blocking: celebrate() starts it, service() (called from every key poll) animates it and restores the
// previous colour when done.
#pragma once
#include <Arduino.h>

namespace lights {

void begin();               // after M5Cardputer.begin(): brings up the LED driver
bool available();           // the driver reported an RGB LED. This says nothing about where it sits or whether the case lets light through.
bool active();
bool needsFullBacklight();  // the LED is powered through the backlight pin (GPIO38): it only works while the backlight is at full brightness
void celebrate(bool force = false);  // ~4.5 s smooth multicolour show. Does nothing if unavailable or switched off in Settings (force: test button).
void set(uint8_t r, uint8_t g, uint8_t b);  // steady colour (developer console); becomes the colour restored after a show
void service();
const char *status();       // for the developer console and the About screen

}  // namespace lights
