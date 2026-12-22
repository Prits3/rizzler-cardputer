// Cyberdeck for the M5Stack Cardputer-ADV. Boots straight to the home screen; nothing requires Wi-Fi, a laptop or an account.
#include <M5Cardputer.h>
#include <esp_system.h>

#include "app.h"
#include "devconsole.h"
#include "prefs.h"
#include "lights.h"
#include "rizzler.h"
#include "storage.h"
#include "version.h"

static const char *resetName(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON: return "power-on";
    case ESP_RST_SW: return "software";
    case ESP_RST_PANIC: return "PANIC";
    case ESP_RST_INT_WDT: return "int-wdt";
    case ESP_RST_TASK_WDT: return "task-wdt";
    case ESP_RST_WDT: return "wdt";
    case ESP_RST_BROWNOUT: return "BROWNOUT";
    case ESP_RST_DEEPSLEEP: return "deepsleep";
    default: return "other";
  }
}

// The default 8 KB loop stack is too small for the storage-backed screens (tracker Save/Open overflowed it and reset the deck).
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

void setup() {
  devc::begin();
  auto cfg = M5.config();
  M5Cardputer.begin(cfg, true);
  lights::begin();
  prefsLoad();
  ui::begin();
  storage::begin();
  rizzler::begin();

  esp_reset_reason_t rr = esp_reset_reason();
  devc::logf("CYBERDECK v%s boot (Cardputer-ADV, build %s %s)", FW_VERSION, __DATE__, __TIME__);
  devc::logf("reset=%s heap=%u flash=%uMB fs=%s sd=%s nvs=%s", resetName(rr), (unsigned)ESP.getFreeHeap(), (unsigned)(ESP.getFlashChipSize() >> 20), storage::flashStatus(),
             storage::sdOk() ? "present" : "none", P.nvsOk ? "ok" : "FAULT");
  devc::logf("battery=%d%% wifi=%s led=%s", ui::batteryPercent(), P.ssid.length() ? "saved (optional)" : "not set (optional)", lights::status());

  // Boot: the RGB LED lights up and the welcome screen (floating Rizzler) waits for any key. Nothing waits for a network, host or pairing.
  lights::celebrate();  // respects Settings > Victory lights
  runWelcome();
  ui::clearHome();

  if (P.game.points == 0 && P.progress.casesClosed == 0) rizzler::sayText("Hi, I'm Rizzler! Press Enter on Missions.", 9000);  // first run
  else rizzler::say(dk::Say::Greet);
  if (rr == ESP_RST_PANIC || rr == ESP_RST_INT_WDT || rr == ESP_RST_TASK_WDT || rr == ESP_RST_WDT)
    ui::toast("Restarted after an error. Your saved data is safe.", 4, 6000);
  else if (!P.nvsOk)
    ui::toast("Settings storage has a fault. Defaults are in use.", 4, 6000);
  else if (!storage::flashOk() && !storage::sdOk())
    ui::toast("No storage available. Notes are off; everything else works.", 4, 6000);
}

void loop() { runHome(); }
