// Rizzler on the device: renders the pre-converted frames, owns the pet state and the current speech line.
#pragma once
#include <M5Cardputer.h>

#include "rizzler_logic.h"

namespace rizzler {

constexpr int PET_W = 64, PET_H = 67;  // 64x64 art plus 3 rows of headroom for the 1-2 px bob

void begin();
void touch();                              // any key press: wakes Rizzler (and may produce a wake-up line)
bool tick();                               // advance the animation from elapsed time; true when the pet must be redrawn
void draw(LovyanGFX &g, int x, int y);     // current frame into g (PET_W x PET_H window at x,y)
void blit(int x, int y);                   // draw into the canvas AND directly to the panel: updates only the pet rectangle
void drawSmall(LovyanGFX &g, int x, int y, int frame);  // 32x32 icon (toasts)

void event(dk::PetEvent e);
void acknowledge();                        // calm down after a focus announcement
dk::Mood mood();
int frame();

// Speech. say() with requested=false only speaks if the talkativeness setting allows it.
bool say(dk::Say s, bool requested = false);
void sayText(const String &s, uint32_t ms = 7000);  // an arbitrary line (e.g. a mission hint)
const String &speech();
bool speaking();
uint32_t speechVersion();                  // changes whenever the visible speech changes (screens redraw only then)
void maybeChatter();                       // called by the home screen: rare, only when chatty and idle

void announceFocusDone(uint32_t newMilestones);
void announceMilestones(uint32_t mask);    // toast for newly earned milestones

}  // namespace rizzler
