// Settings, progress and mission save, kept in NVS (Preferences). Every read has a safe default: if NVS is unavailable the
// device still works and says so (P.nvsOk == false) instead of failing.
#pragma once
#include <Arduino.h>

#include "game_logic.h"
#include "rizzler_logic.h"

struct Prefs {
  bool sound = true;
  uint8_t volume = 3;      // 1..5
  uint8_t brightness = 3;  // 1..5
  uint8_t dim = 1;         // index into kDimMs: 30 s, 1 min, 2 min, 5 min, never
  bool large = false;      // large body text
  uint8_t talk = 0;        // dk::Talk
  bool trkTour = false;    // the tracker's first-use walkthrough was shown (or skipped)
  bool lights = true;      // victory light show on the RGB LED (only if the board has one)
  String ssid, pass;       // OPTIONAL Wi-Fi, used only by tools that need a network
  dk::Progress progress;
  dk::Game game;
  bool nvsOk = true;
};
extern Prefs P;

constexpr uint32_t kDimMs[5] = {30000, 60000, 120000, 300000, 0};
const char *dimLabel(int i);
uint8_t brightnessValue();  // 0..255 for the panel
uint8_t volumeValue();      // 0..255 for the speaker

void prefsLoad();
void prefsSave();
void progressSave();
void gameSave();
String missionLoad(int level);
bool missionSave(int level, const String &s);
void missionClear(int level);
void prefsResetProgress();  // milestones, points, level progress and mission saves (settings are kept)
