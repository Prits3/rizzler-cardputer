#include "prefs.h"

#include <Preferences.h>

Prefs P;
static const char *NS = "deck";

const char *dimLabel(int i) {
  static const char *L[5] = {"30 s", "1 min", "2 min", "5 min", "Never"};
  return (i >= 0 && i < 5) ? L[i] : "?";
}
uint8_t brightnessValue() {
  static const uint8_t V[5] = {25, 55, 95, 150, 220};
  return V[constrain((int)P.brightness, 1, 5) - 1];
}
uint8_t volumeValue() {
  static const uint8_t V[5] = {40, 90, 140, 190, 240};
  return V[constrain((int)P.volume, 1, 5) - 1];
}

void prefsLoad() {
  Preferences p;
  if (!p.begin(NS, false)) {  // read-write so the namespace is created on first boot
    P.nvsOk = false;
    return;
  }
  P.nvsOk = true;
  // One-time import of the Wi-Fi name/password from the previous firmware's namespace, then remove its pairing secrets.
  if (!p.getBool("mig", false)) {
    Preferences old;
    if (old.begin("oyster", false)) {
      String s = old.getString("ssid", ""), w = old.getString("pass", "");
      if (s.length()) {
        p.putString("ssid", s);
        p.putString("pass", w);
      }
      old.clear();
      old.end();
    }
    p.putBool("mig", true);
  }
  P.sound = p.getBool("sound", true);
  P.volume = constrain((int)p.getUChar("vol", 3), 1, 5);
  P.brightness = constrain((int)p.getUChar("bri", 3), 1, 5);
  P.dim = (uint8_t)constrain((int)p.getUChar("dim", 1), 0, 4);
  P.large = p.getBool("large", false);
  P.lights = p.getBool("lights", true);
  P.trkTour = p.getBool("trkt", false);
  P.talk = (uint8_t)constrain((int)p.getUChar("talk", 0), 0, 2);
  P.ssid = p.getString("ssid", "");
  P.pass = p.getString("pass", "");
  P.progress = dk::Progress::parse(p.getString("prog", "").c_str());
  P.game = dk::Game::parse(p.getString("game", "").c_str());
  // the deck never links to a laptop: wipe anything an earlier build may have stored for that (device id, shared secret, pinned certificate)
  for (const char *k : {"oyhost", "oyport", "oydev", "oysec", "oycert"})
    if (p.isKey(k)) p.remove(k);
  if (p.isKey("m1")) p.remove("m1");  // the single-case save of the first version
  p.end();
}

void prefsSave() {
  Preferences p;
  if (!p.begin(NS, false)) {
    P.nvsOk = false;
    return;
  }
  p.putBool("sound", P.sound);
  p.putUChar("vol", P.volume);
  p.putUChar("bri", P.brightness);
  p.putUChar("dim", P.dim);
  p.putBool("large", P.large);
  p.putBool("lights", P.lights);
  p.putBool("trkt", P.trkTour);
  p.putUChar("talk", P.talk);
  p.putString("ssid", P.ssid);
  p.putString("pass", P.pass);
  p.end();
}

void progressSave() {
  Preferences p;
  if (!p.begin(NS, false)) {
    P.nvsOk = false;
    return;
  }
  p.putString("prog", P.progress.serialize().c_str());
  p.end();
}

void gameSave() {
  Preferences p;
  if (!p.begin(NS, false)) {
    P.nvsOk = false;
    return;
  }
  p.putString("game", P.game.serialize().c_str());
  p.end();
}

static String missionKey(int level) { return String("ms") + (level < 0 ? 0 : level > 9 ? 9 : level); }

String missionLoad(int level) {
  Preferences p;
  if (!p.begin(NS, true)) return "";
  String s = p.getString(missionKey(level).c_str(), "");
  p.end();
  return s;
}

bool missionSave(int level, const String &s) {
  Preferences p;
  if (!p.begin(NS, false)) {
    P.nvsOk = false;
    return false;
  }
  bool ok = p.putString(missionKey(level).c_str(), s) > 0;
  p.end();
  return ok;
}

void missionClear(int level) {
  Preferences p;
  if (!p.begin(NS, false)) return;
  p.remove(missionKey(level).c_str());
  p.end();
}

void prefsResetProgress() {
  P.progress = dk::Progress();
  P.game = dk::Game();
  progressSave();
  gameSave();
  for (int i = 0; i < dk::kLevelCount; i++) missionClear(i);
  P.trkTour = false;  // the Make a beat walkthrough is offered again
  prefsSave();
}
