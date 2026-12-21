// Settings: everything is optional and changes take effect immediately.
#include "app.h"
#include "lights.h"
#include "prefs.h"
#include "rizzler.h"
#include "storage.h"
#include "version.h"

namespace {

const char *const TALK[3] = {"Chatty", "Quiet", "Silent"};

String detail(int i, uint16_t &c) {
  c = ui::DIM;
  switch (i) {
    case 0: return P.sound ? "On" : "Off";
    case 1: return String(P.volume) + "/5";
    case 2: return String(P.brightness) + "/5";
    case 3: return dimLabel(P.dim);
    case 4: return P.large ? "Large" : "Normal";
    case 5: return TALK[P.talk % 3];
    case 6: return !lights::available() ? "no LED" : P.lights ? "On" : "Off";
    case 8: return P.ssid.length() ? P.ssid.substring(0, 14) : String("not set");
    case 9: return storage::sdOk() ? "microSD" : "flash";
    default: return "";
  }
}

void wifiMenu() {
  while (true) {
    ui::setScreen("settings-wifi");
    if (ui::homePending()) return;
    static const char *const items[3] = {"Set name + password", "Forget Wi-Fi", "About Wi-Fi"};
    int r = ui::menu("WI-FI (OPTIONAL)", items, 3, 0);
    if (r < 0) return;
    if (r == 0) {
      if (wifiSetupFlow()) ui::toast("Wi-Fi details saved on this device.", 8, 2500);
    } else if (r == 1) {
      if (!P.ssid.length()) ui::message("Wi-Fi", "Nothing is saved.");
      else if (ui::confirm("Forget Wi-Fi?", String("Remove \"") + P.ssid + "\" and its password from this device?")) {
        P.ssid = "";
        P.pass = "";
        prefsSave();
      }
    } else {
      ui::message("ABOUT WI-FI", "Nothing needs Wi-Fi, and the radio stays off unless you open the Wi-Fi survey (it only listens) or Tools > Connectivity (optional, and it tells you if the password is wrong). The password stays on this device and Tab shows it while you type.");
    }
  }
}

void storageMenu() {
  while (true) {
    ui::setScreen("settings-storage");
    if (ui::homePending()) return;
    static const char *const items[2] = {"Retry microSD card", "Reset internal storage"};
    int r = ui::menu("STORAGE", items, 2, 0);
    if (r < 0) return;
    if (r == 0) {
      bool ok = storage::retrySd();
      ui::message("microSD", ok ? String("Card found: ") + storage::sdTypeName() + ". New notes will be saved there." : String("No readable card found. Notes use internal flash until one is inserted."),
                  ok ? ui::ACC : ui::WARN);
    } else {
      if (ui::confirm("Reset internal storage?", "This erases every note and tracker song kept on internal flash (not the microSD card, not your settings). This cannot be undone.", "Ent continue  Esc cancel") &&
          ui::confirm("Really erase?", "Last chance. Erase internal flash storage now?", "Ent ERASE  Esc cancel")) {
        bool ok = storage::formatFlash();
        ui::message("Storage", ok ? "Internal storage was reset and is ready to use." : "The reset failed. The device still works, but notes on flash cannot be saved.", ok ? ui::ACC : ui::BAD);
      }
    }
  }
}

}  // namespace

void runSettings() {
  int sel = 0;
  while (true) {
    ui::setScreen("settings");
    if (ui::homePending()) return;
    static const char *const items[13] = {"Sound", "Volume", "Brightness", "Screen dim", "Text size", "Rizzler chatter", "Victory lights", "Test celebration", "Wi-Fi (optional)", "Storage", "Reset progress", "Controls guide", "About"};
    sel = ui::menu("SETTINGS", items, 13, sel, ui::Tag::None, detail);
    if (sel < 0) return;
    switch (sel) {
      case 0: P.sound = !P.sound; prefsSave(); ui::beep(ui::Beep::Select); break;
      case 1: P.volume = P.volume % 5 + 1; prefsSave(); ui::beep(ui::Beep::Select); break;
      case 2: P.brightness = P.brightness % 5 + 1; prefsSave(); ui::applyBrightness(); break;
      case 3: P.dim = (P.dim + 1) % 5; prefsSave(); break;
      case 4: P.large = !P.large; prefsSave(); break;
      case 5: P.talk = (P.talk + 1) % 3; prefsSave(); rizzler::sayText(String("Chatter: ") + TALK[P.talk]); break;
      case 6:
        if (!lights::available()) ui::message("Victory lights", "No controllable RGB LED was found on this board, so there is nothing to switch.", ui::WARN);
        else { P.lights = !P.lights; prefsSave(); ui::beep(ui::Beep::Select); }
        break;
      case 7:
        ui::jingle();
        lights::celebrate(true);
        ui::toast(lights::available() ? "Celebration sent to the RGB LED and speaker." : "Sound only: no RGB LED on this board.", 8, 3000);
        break;
      case 8: wifiMenu(); break;
      case 9: storageMenu(); break;
      case 10:
        if (ui::confirm("Reset progress?", "Clears milestones, scores and the saved mission. Settings, notes and Wi-Fi are kept.", "Ent reset  Esc cancel")) {
          prefsResetProgress();
          ui::toast("Progress cleared. Fresh start.", 9, 3000);
        }
        break;
      case 11: runHelp(); break;
      default:
        ui::message("ABOUT",
                    String("Rizzler CYBERDECK v" FW_VERSION " for the M5Stack Cardputer-ADV.\nStandalone: no account, cloud, Wi-Fi or app.\n\nBuilt ") + __DATE__ +
                        "\n\nCredits: see CREDITS.md in the repo.\nMusic tracker adapted from Cardputer-Adv-Tracker (MIT).");
        break;
    }
  }
}
