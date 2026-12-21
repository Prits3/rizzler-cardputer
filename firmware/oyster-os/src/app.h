// Screens. Each blocks until the user leaves it (Esc = back one level, Opt = all the way home).
#pragma once
#include <Arduino.h>

#include "ui.h"

void runHome();           // never returns: the menu with Rizzler. The G0 button (or boot) shows the welcome screen first.
void runWelcome();        // floating Rizzler + "Welcome to Rizzler"; any key continues to the menu
void runRizzlerPanel();
void runHelp();           // controls guide (Rizzler gets curious)
void runMissions();       // Cyber Escape Room (entirely offline fiction)
void runTools();          // Wi-Fi survey, connectivity check, device info, tracker
void runNotes();          // notes + security checklists
void runFocus();          // timer + stopwatch
void runSettings();
void runTracker();        // app_tracker.cpp: music tracker with LittleFS save/load
void runWifiSurvey();
void runConnectivity();
void runDeviceInfo();
void requestWifiSetup(bool force);  // ask for Wi-Fi details only when a tool needs them; returns after saving or cancelling
bool wifiSetupFlow();               // enter name + password; true if saved
void runChat();                     // app_chat.cpp: Ask Oyster (offline helper, fixed answers, labelled not AI)
String missionChatHint();           // app_missions.cpp: one progressive hint for the level in play (free, like `hint`)
