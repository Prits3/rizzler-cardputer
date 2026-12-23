// "Make a beat": the tracker screen of the deck.
//
// The sound engine, drum and synth voices, note table, demo line and save-file format are ported from Cardputer-Adv-Tracker
// (MIT, upstream commit 5c7e4f7a, see CREDITS.md) and live in tracker_logic.*. The screens, controls, starter beats, walkthrough and
// the save / draft handling in this file are new and replace the upstream interface.
//
// Model: a grid of 7 sounds (Kick, Snare, Hi-hat, Clap, Bass, Lead, Bell) by 16 steps. Move with ; . , / (the arrow-printed keys),
// Enter turns a step on or off, Space plays and stops. Everything else is on the screen or in the controls guide (H).
#include <LittleFS.h>
#include <M5Cardputer.h>

#include <cctype>
#include <cstring>

#include "app.h"
#include "prefs.h"
#include "storage.h"
#include "tracker_logic.h"

using namespace trk;
using ui::cv;

namespace {

constexpr int SCREEN_W = ui::W;
constexpr const char *DIR = "/trk";

// ---- the seven sounds -------------------------------------------------------------------------------------------------------------
struct Row {
  const char *name;
  const char *blurb;  // one short line under the name, <= 16 chars
};
const Row ROWS[NUM_ROWS] = {
    {"Kick", "The low thump."},
    {"Snare", "The sharp crack."},
    {"Hi-hat", "The tight tick."},
    {"Clap", "The hand clap."},
    {"Bass", "The deep hum."},
    {"Lead", "The bright tune."},
    {"Bell", "The shiny ping."},
};
// Palette: the deck's own navy, lavender and mint. Lavender = the sound being edited, mint = the others, amber = the play head.
constexpr uint16_t C_BG = ui::BG, C_PANEL = ui::PANEL, C_LINE = ui::LINE, C_FG = ui::FG, C_DIM = ui::DIM, C_MINT = ui::ACC, C_LAV = ui::GAME, C_AMBER = ui::WARN;
constexpr uint16_t C_EMPTY = ui::rgb(30, 28, 66), C_EDGE = ui::rgb(70, 66, 122), C_HEAD_BG = ui::rgb(58, 44, 20);
constexpr uint16_t C_LAV_DIM = ui::rgb(100, 88, 142), C_MINT_DIM = ui::rgb(54, 112, 104);
constexpr uint16_t C_FAINT = C_LINE, C_OK = C_MINT, C_WARN = C_AMBER, C_INFO = C_LAV, C_KEY = C_LAV;

// ---- volume and mute (kept for the whole session; not part of the song) -------------------------------------------------------------
uint8_t volLevel = 8;  // 0..10
bool muted = false;
uint8_t masterVolume() { return muted ? 0 : (uint8_t)(volLevel * 25); }

constexpr int AUDIO_BUF_LEN = 256;

// ---- audio -------------------------------------------------------------------------------------------------------------
Engine eng;
int16_t audioBuf[3][AUDIO_BUF_LEN];  // three buffers: M5Unified keeps a queued buffer's pointer, so never refill a queued one
volatile bool audioRun = false;
volatile bool audioDone = true;
TaskHandle_t audioHandle = nullptr;

m5::speaker_config_t savedSpkCfg;
uint8_t savedVolume = 0;
bool savedSpkRunning = false;

void audioTaskFn(void *) {
  int cur = 0;
  auto &sp = M5Cardputer.Speaker;
  while (audioRun) {
    // At most one buffer may still be queued/playing before we refill another one.
    while (audioRun && sp.isPlaying(0) >= 2) vTaskDelay(1);
    if (!audioRun) break;
    eng.render(audioBuf[cur], AUDIO_BUF_LEN);
    while (audioRun && !sp.playRaw(audioBuf[cur], AUDIO_BUF_LEN, SAMPLE_RATE, false, 1, 0)) vTaskDelay(1);
    cur = (cur + 1) % 3;
  }
  audioDone = true;
  vTaskDelete(nullptr);
}

bool startAudio() {
  auto &sp = M5Cardputer.Speaker;
  savedSpkCfg = sp.config();
  savedVolume = sp.getVolume();
  savedSpkRunning = sp.isRunning();
  sp.end();  // begin() is a no-op while running, so end() first for the new config to take effect
  auto c = savedSpkCfg;
  c.sample_rate = SAMPLE_RATE;
  c.task_priority = 3;  // above the generator task
  c.dma_buf_count = 4;
  c.dma_buf_len = AUDIO_BUF_LEN;
  sp.config(c);
  if (!sp.begin()) return false;
  sp.setVolume(masterVolume());
  audioRun = true;
  audioDone = false;
  if (xTaskCreatePinnedToCore(audioTaskFn, "trk_audio", 8192, nullptr, 1, &audioHandle, 0) != pdPASS) {
    audioRun = false;
    audioDone = true;
    return false;
  }
  return true;
}

// Stop the generator, silence the speaker and put it back exactly as Oyster had it.
void stopAudio() {
  auto &sp = M5Cardputer.Speaker;
  eng.playing = false;
  audioRun = false;
  for (int i = 0; i < 100 && !audioDone; i++) delay(5);
  if (!audioDone && audioHandle) {  // should not happen; do not leave a task writing into freed state
    vTaskDelete(audioHandle);
    audioDone = true;
  }
  audioHandle = nullptr;
  sp.stop();
  sp.end();
  sp.config(savedSpkCfg);
  if (savedSpkRunning) sp.begin();
  sp.setVolume(savedVolume);
}


// ---- state --------------------------------------------------------------------------------------------------------------------------
enum View : uint8_t { V_FOCUS, V_GRID, V_TUNE, V_HELP };
struct SlotInfo {
  bool exists = false;
  LoadResult res = LoadResult::Ok;
  char name[NAME_LEN + 1] = {0};
  uint16_t bpm = 0;
};
struct App {
  View view = V_FOCUS;
  uint8_t row = 0, step = 0;
  uint8_t soundSel = 0;  // selected setting on the Sound screen
  uint8_t helpPage = 0;
  uint8_t tour = 0;      // 0 = off, 1..5 = walkthrough step
  bool dirty = false;    // edited since it was started, opened or saved
  bool draft = false;    // restored from a draft left by an earlier visit
  bool storageOk = true;
  int slot = -1;         // slot last opened or saved
  bool redraw = true;
  String msg;
  uint16_t msgColor = C_OK;
  uint32_t msgUntil = 0;
  uint32_t fxUntil = 0;   // short "you just did that" effects: a lit button, a flashing cursor, the tempo number
  int8_t fxBtn = -1;      // which on-screen button lights up (0 sound, 1 tempo, 2 volume, 3 save)
  bool fxStep = false, fxTempo = false;
  uint16_t fxCol = 0;
  SynthCell lastNote[NUM_SYNTHS] = {{TN_C, 2, false, false}, {TN_G, 4, false, false}, {TN_C, 5, false, false}};  // what a new step on that sound plays
  SlotInfo info[NUM_SLOTS];
} A;

enum TourEvent : uint8_t { EV_NONE, EV_PLAY, EV_MOVE, EV_TOGGLE, EV_SPEED, EV_SAVE };

Pattern &pat() { return eng.song.patterns[eng.curPattern.load() % NUM_PATTERNS]; }
bool isDrumRow(int r) { return r < NUM_DRUMS; }
void touch() {
  A.dirty = true;
  A.redraw = true;
}
void say(const String &m, uint16_t col = C_OK) {  // feedback for what the last key did, shown for 3 s where the cursor readout is
  A.msg = m;
  A.msgColor = col;
  A.msgUntil = millis() + 3000;
  A.redraw = true;
}
void applyVolume() { M5Cardputer.Speaker.setVolume(masterVolume()); }

void tourEvent(TourEvent e) {  // the walkthrough moves on when you actually do what it asked
  if (!A.tour || e != (TourEvent)A.tour) return;
  if (A.tour == 5) {
    A.tour = 0;
    say("Walkthrough finished. H = all the keys.", C_INFO);
  } else {
    A.tour++;
  }
  A.redraw = true;
}

// ---- files --------------------------------------------------------------------------------------------------------------------------
enum class Rd { Ok, Missing, IoError, Invalid };

Rd readPath(const char *path, Song &out, LoadResult &why) {
  if (!LittleFS.exists(path)) return Rd::Missing;
  File f = LittleFS.open(path, "r");
  if (!f) return Rd::IoError;
  size_t sz = f.size();
  if (sz > FILE_LEN + 64) {  // refuse oversized files without reading them
    f.close();
    why = LoadResult::TooLong;
    return Rd::Invalid;
  }
  static uint8_t buf[FILE_LEN + 64];  // static: the UI runs on one task and this keeps big buffers off its small stack
  size_t n = f.read(buf, sz);
  f.close();
  if (n != sz) return Rd::IoError;
  why = deserialize(buf, n, out);
  return why == LoadResult::Ok ? Rd::Ok : Rd::Invalid;
}
Rd readSlot(int slot, Song &out, LoadResult &why) {
  char path[32];
  if (!slotPath(slot, path, sizeof path)) return Rd::IoError;
  return readPath(path, out, why);
}

// A save interrupted between "temp written" and "renamed" leaves a .tmp file. Finish it if it is valid, else drop it.
void recoverTmp(const char *tmp, const char *fin) {
  if (!LittleFS.exists(tmp)) return;
  bool good = false;
  if (!LittleFS.exists(fin)) {
    File f = LittleFS.open(tmp, "r");
    if (f && f.size() == FILE_LEN) {
      static uint8_t buf[FILE_LEN];
      static Song t;
      good = f.read(buf, FILE_LEN) == FILE_LEN && deserialize(buf, FILE_LEN, t) == LoadResult::Ok;
    }
    if (f) f.close();
  }
  if (good && LittleFS.rename(tmp, fin)) return;
  LittleFS.remove(tmp);
}

void scanSlots() {
  if (!A.storageOk) return;
  if (!LittleFS.exists(DIR)) LittleFS.mkdir(DIR);
  for (int i = 0; i < NUM_SLOTS; i++) {
    char tmp[32], fin[32];
    if (slotTmpPath(i, tmp, sizeof tmp) && slotPath(i, fin, sizeof fin)) recoverTmp(tmp, fin);
    SlotInfo &s = A.info[i];
    s = SlotInfo();
    static Song t;
    LoadResult why = LoadResult::Ok;
    Rd r = readSlot(i, t, why);
    s.exists = r != Rd::Missing;
    s.res = r == Rd::Ok ? LoadResult::Ok : (r == Rd::IoError ? LoadResult::TooShort : why);
    if (r == Rd::Ok) {
      std::strncpy(s.name, t.name, NAME_LEN);
      s.bpm = t.bpm;
    }
  }
}

// Atomic save: write the temp file, read it back and compare, then rename over the final file.
bool saveFile(const char *fin, const char *tmp, String &err, const Song &song) {
  if (!LittleFS.exists(DIR) && !LittleFS.mkdir(DIR)) {
    err = "the folder could not be created";
    return false;
  }
  static uint8_t buf[FILE_LEN];
  size_t n = serialize(song, buf, sizeof buf);
  if (n != FILE_LEN) {
    err = "the beat could not be converted for saving";
    return false;
  }
  if (LittleFS.totalBytes() - LittleFS.usedBytes() < FILE_LEN * 2 + 4096) {
    err = "the storage is full";
    return false;
  }
  File f = LittleFS.open(tmp, "w");
  if (!f) {
    err = "the file could not be opened for writing";
    return false;
  }
  size_t w = f.write(buf, n);
  f.close();
  if (w != n) {
    LittleFS.remove(tmp);
    err = "writing to storage failed";
    return false;
  }
  {
    File v = LittleFS.open(tmp, "r");
    static uint8_t chk[FILE_LEN];
    bool same = v && v.size() == n && v.read(chk, n) == n && std::memcmp(chk, buf, n) == 0;
    if (v) v.close();
    if (!same) {
      LittleFS.remove(tmp);
      err = "the copy read back from storage did not match";
      return false;
    }
  }
  if (!LittleFS.rename(tmp, fin)) {  // some backends refuse to replace an existing file; retry after removing it
    LittleFS.remove(fin);
    if (!LittleFS.rename(tmp, fin)) {
      err = "the file could not be put in place";
      return false;
    }
  }
  File c = LittleFS.open(fin, "r");
  bool ok = c && c.size() == n;
  if (c) c.close();
  if (!ok) {
    err = "the saved file failed its final check";
    return false;
  }
  return true;
}
bool saveSlotFile(int slot, String &err, const Song &song) {
  char tmp[32], fin[32];
  if (!slotTmpPath(slot, tmp, sizeof tmp) || !slotPath(slot, fin, sizeof fin)) {
    err = "that slot does not exist";
    return false;
  }
  return saveFile(fin, tmp, err, song);
}
bool saveDraft(String &err) {
  char tmp[32], fin[32];
  if (!A.storageOk) {
    err = "the deck's storage is not available";
    return false;
  }
  if (!draftTmpPath(tmp, sizeof tmp) || !draftPath(fin, sizeof fin)) {
    err = "no draft file name";
    return false;
  }
  return saveFile(fin, tmp, err, eng.song);
}
void removeDraft() {
  if (!A.storageOk) return;
  char tmp[32], fin[32];
  if (draftPath(fin, sizeof fin)) LittleFS.remove(fin);
  if (draftTmpPath(tmp, sizeof tmp)) LittleFS.remove(tmp);
}

// ---- drawing helpers -----------------------------------------------------------------------------------------------------------------
void txt(int x, int y, const String &t, uint16_t col) {
  cv.setTextSize(1);
  cv.setTextColor(col);
  cv.setCursor(x, y);
  cv.print(t);
}
// "Space play/stop": the key in yellow, the words in grey. Returns the x after it.
int keyHint(int x, int y, const char *key, const char *what) {
  txt(x, y, key, C_KEY);
  x += (int)std::strlen(key) * 6 + 3;
  txt(x, y, what, C_DIM);
  return x + (int)std::strlen(what) * 6 + 6;
}
String clip(const String &s, int maxChars) { return (int)s.length() <= maxChars ? s : s.substring(0, maxChars); }

// ---- drawing: shared pieces ---------------------------------------------------------------------------------------------------------
void txtS(int x, int y, const String &t, uint16_t col, int scale) {
  cv.setTextSize(scale);
  cv.setTextColor(col);
  cv.setCursor(x, y);
  cv.print(t);
  cv.setTextSize(1);
}
int textW(const String &t, int scale) { return (int)t.length() * 6 * scale; }
String upper(String t) {
  t.toUpperCase();
  return t;
}
bool fxOn() { return (int32_t)(millis() - A.fxUntil) < 0; }
void startFx(int btn, bool step, bool tempo, uint16_t col) {  // lights something up for 0.3 s so every key press shows
  A.fxBtn = (int8_t)btn;
  A.fxStep = step;
  A.fxTempo = tempo;
  A.fxCol = col;
  A.fxUntil = millis() + 300;
  A.redraw = true;
}
bool laneOff(int r) { return r < NUM_DRUMS ? eng.song.drumMute : eng.song.synthMute[r - NUM_DRUMS]; }
int laneHits(int r) {
  int n = 0;
  for (int s = 0; s < NUM_STEPS; s++) n += cellOn(pat(), r, s);
  return n;
}

// The play state is a pill with a symbol and a word, so it never depends on colour: a solid mint pill with a triangle, or an outline with a square.
void drawStatePill(int x, int y, int w, int h) {
  if (eng.playing) {
    cv.fillRoundRect(x, y, w, h, h / 2, C_MINT);
    cv.fillTriangle(x + 6, y + 3, x + 6, y + h - 4, x + 13, y + h / 2, C_BG);
    txtS(x + 18, y + (h - 8) / 2, "PLAYING", C_BG, 1);
  } else {
    cv.fillRoundRect(x, y, w, h, h / 2, C_BG);
    cv.drawRoundRect(x, y, w, h, h / 2, C_LAV);
    cv.fillRect(x + 6, y + h / 2 - 3, 7, 7, C_LAV);
    txtS(x + 18, y + (h - 8) / 2, "STOPPED", C_LAV, 1);
  }
}

// big = the beat screens (name, play state, tempo in large type). Small = the Tune and Help screens, which need the room.
void drawHeader(bool big) {
  const String nm = A.draft ? String("Draft") : String(eng.song.name[0] ? eng.song.name : "New beat");
  const String bpm = String((int)eng.song.bpm);
  if (big) {
    const int sc = nm.length() <= 6 ? 2 : 1;
    const String shown = clip(nm, sc == 2 ? 6 : 13);
    txtS(6, sc == 2 ? 3 : 7, shown, C_FG, sc);
    if (A.dirty) cv.fillCircle(6 + textW(shown, sc) + 5, 10, 2, C_AMBER);  // unsaved
    drawStatePill(98, 3, 66, 14);
    txtS(213 - textW(bpm, 2), 3, bpm, (fxOn() && A.fxTempo) ? C_MINT : C_FG, 2);
    txtS(216, 11, "BPM", C_DIM, 1);
    cv.drawFastHLine(0, 20, SCREEN_W, C_LINE);
  } else {
    txtS(4, 3, clip(nm, 9) + (A.dirty ? "*" : ""), A.dirty ? C_AMBER : C_FG, 1);
    if (eng.playing) {
      cv.fillTriangle(84, 2, 84, 10, 91, 6, C_MINT);
      txtS(96, 3, "PLAYING", C_MINT, 1);
    } else {
      cv.fillRect(84, 3, 7, 7, C_LAV);
      txtS(96, 3, "STOPPED", C_LAV, 1);
    }
    if (muted) txtS(146, 3, "MUTED", C_AMBER, 1);
    txtS(238 - textW(bpm + " BPM", 1), 3, bpm + " BPM", C_FG, 1);
    cv.drawFastHLine(0, 12, SCREEN_W, C_LINE);
  }
}

String stateLine() {  // the grid screen's one line about the selected step
  const int r = A.row, s = A.step;
  const bool on = cellOn(pat(), r, s);
  const String head = String(ROWS[r].name) + ", step " + (s + 1) + ": ";
  if (!on) return head + "off";
  if (isDrumRow(r)) return head + "on";
  const SynthCell &c = pat().synth[r - NUM_DRUMS][s];
  char nb[8];
  noteLabel(c.note, c.octave, nb);
  return head + nb + (c.accent ? " accent" : "") + (c.slide ? " glide" : "");
}

void drawCoach(int y0) {  // the walkthrough replaces the buttons and key lines while it is on
  static const char *const L1[5] = {"Press SPACE to play the starter beat.", "Press / to move to the next step.", "Press ENTER to add or remove a sound.", "Press = for faster, - for slower.", "Press S to save your beat."};
  static const char *const L2[5] = {"Press SPACE again to stop it.", "; and . pick another sound.", "You will hear it on that step.", "That is the tempo, in beats per minute.", "Esc leaves. H shows every key."};
  const int t = A.tour - 1;
  const int h = 135 - y0 - 1;
  cv.fillRoundRect(4, y0, 232, h, 4, C_PANEL);
  cv.drawRoundRect(4, y0, 232, h, 4, C_LAV);
  txtS(10, y0 + 3, String("WALKTHROUGH ") + A.tour + "/5", C_LAV, 1);
  txtS(236 - 6 - textW("Esc skip", 1), y0 + 3, "Esc skip", C_DIM, 1);
  txtS(10, y0 + 12, L1[t], C_FG, 1);
  txtS(10, y0 + 21, L2[t], C_DIM, 1);
}

// The key lines under the beat screens. Line 2 is the same everywhere; line 1 is the play / edit keys, or a message about what the last key did (3 s).
bool msgOn() { return A.msg.length() && (int32_t)(millis() - A.msgUntil) < 0; }
void drawNavKeys(int y) {
  int x = keyHint(6, y, "; .", "sound");
  x = keyHint(x, y, ", /", "step");
  x = keyHint(x, y, "H", "help");
  keyHint(x, y, "Esc", "exit");
}
void drawPlayKeys(int y, bool grid) {
  int x = keyHint(6, y, "Space", "play/stop");
  x = keyHint(x, y, "Enter", "on/off");
  keyHint(x, y, "Tab", grid ? "focus" : "grid");
}

// A sound's character as a little picture: bars whose height follows how that sound dies away. Purely decorative, never a measurement.
float waveAmp(int lane, int i, int n) {
  const float t = (float)i / (float)n;
  const float j = (float)(((uint32_t)(i + 3) * 2654435761u) >> 24) / 255.0f;  // fixed pseudo-random 0..1
  switch (lane) {
    case 0: return expf(-3.0f * t) * (0.65f + 0.35f * j);                                  // kick: a thump that falls away
    case 1: return expf(-3.5f * t) * (0.35f + 0.65f * j);                                  // snare: a noisy crack
    case 2: return expf(-10.0f * t) * (0.5f + 0.5f * j);                                   // hi-hat: a tiny tick
    case 3: {                                                                               // clap: three quick slaps, then a tail
      const float spike = (i % 9 < 2) ? 1.0f : 0.3f;
      return (t < 0.3f ? spike : 0.3f * expf(-5.0f * (t - 0.3f))) * (0.7f + 0.3f * j);
    }
    case 4: return fabsf(sinf(6.2832f * 2.2f * t)) * expf(-1.0f * t) * 0.9f + 0.08f;      // bass: a slow rounded hum
    case 5: return ((i / 4) % 2 ? 0.35f : 0.65f) * expf(-0.8f * t);                       // lead: steady, blocky
    default: return fabsf(sinf(6.2832f * 5.0f * t)) * expf(-2.4f * t) * 0.9f + 0.05f;    // bell: bright ring
  }
}
void drawWave(int x, int y, int w, int h, int lane, uint16_t col) {
  const int n = w / 3;
  for (int i = 0; i < n; i++) {
    int bh = (int)(waveAmp(lane, i, n) * (h / 2));
    if (bh < 1) bh = 1;
    cv.fillRect(x + i * 3, y + h / 2 - bh, 2, bh * 2, col);
  }
}

void drawButton(int x, int y, int w, int h, const char *key, const char *label, bool lit, uint16_t labelCol) {
  cv.fillRoundRect(x, y, w, h, 3, lit ? C_LAV : C_PANEL);
  const int ty = y + (h - 8) / 2;
  txtS(x + 4, ty, key, lit ? C_BG : C_LAV, 1);
  txtS(x + 4 + (int)std::strlen(key) * 6 + 4, ty, label, lit ? C_BG : labelCol, 1);
}

// ---- Sound Focus: the default screen. One sound at a time, with room to see what it is, and the 16 steps under it. ------------------------
void drawFocus() {
  cv.fillSprite(C_BG);
  drawHeader(true);
  const int r = A.row;
  const bool silent = muted || laneOff(r);
  const int head = eng.playing ? eng.lastStep.load() : -1;
  const bool hitNow = head >= 0 && cellOn(pat(), r, head);

  // the sound card
  cv.fillRoundRect(6, 24, 228, 36, 5, C_PANEL);
  txtS(14, 28, ROWS[r].name, silent ? C_LAV_DIM : C_LAV, 2);
  txtS(14, 47, ROWS[r].blurb, C_DIM, 1);
  drawWave(116, 28, 93, 28, r, hitNow ? C_FG : (silent ? C_MINT_DIM : C_MINT));
  cv.fillTriangle(221, 33, 229, 33, 225, 28, C_DIM);  // ; and . change the sound
  cv.fillTriangle(221, 51, 229, 51, 225, 56, C_DIM);

  // what is being edited
  String left = String("EDITING ") + upper(ROWS[r].name);
  const uint8_t part = eng.curPattern.load() % NUM_PATTERNS;
  if (part) left += String(", PART ") + (char)('A' + part);
  txtS(8, 64, left, C_DIM, 1);
  if (muted) txtS(8 + textW(left, 1) + 6, 64, "MUTED", C_AMBER, 1);
  String right = String("step ") + (A.step + 1);
  if (!isDrumRow(r) && cellOn(pat(), r, A.step)) {
    char nb[8];
    const SynthCell &c = pat().synth[r - NUM_DRUMS][A.step];
    noteLabel(c.note, c.octave, nb);
    right += String(" is ") + nb;
  }
  right += String(", ") + laneHits(r) + " hits";
  txtS(232 - textW(right, 1), 64, right, C_DIM, 1);

  // the 16 steps. A filled lavender block is a sound that will play; a hollow block is silence; a white double frame is you;
  // an amber triangle and amber block is the music itself.
  constexpr int SY = 79, SW = 11, SH = 14;
  auto cx = [](int s) { return 11 + s * 13 + (s / 4) * 3; };
  if (head >= 0) cv.fillTriangle(cx(head) + 1, 73, cx(head) + 9, 73, cx(head) + 5, 78, C_AMBER);
  for (int s = 0; s < NUM_STEPS; s++) {
    const int x = cx(s);
    const bool on = cellOn(pat(), r, s);
    if (on) {
      cv.fillRoundRect(x, SY, SW, SH, 2, s == head ? C_AMBER : (silent ? C_LAV_DIM : C_LAV));
    } else {
      cv.fillRoundRect(x, SY, SW, SH, 2, C_EMPTY);
      cv.drawRoundRect(x, SY, SW, SH, 2, s % 4 == 0 ? C_EDGE : C_LINE);
      if (s == head) cv.drawRoundRect(x, SY, SW, SH, 2, C_AMBER);
    }
  }
  {
    const int x = cx(A.step);
    const uint16_t cc = fxOn() && A.fxStep ? A.fxCol : C_FG;
    const int o = fxOn() && A.fxStep ? 3 : 2;
    cv.drawRoundRect(x - o, SY - o, SW + 2 * o, SH + 2 * o, 3, cc);
    cv.drawRoundRect(x - o + 1, SY - o + 1, SW + 2 * o - 2, SH + 2 * o - 2, 3, cc);
  }

  if (A.tour) {
    drawCoach(97);
  } else {
    int bx = 6;
    const struct {
      const char *k;
      const char *l;
      int id;
    } B[4] = {{"C", "SOUND", 0}, {"-/=", "TEMPO", 1}, {"S", "SAVE", 3}, {"O", "MY BEATS", 4}};
    for (int i = 0; i < 4; i++) {
      const int w = 8 + (int)std::strlen(B[i].k) * 6 + 4 + (int)std::strlen(B[i].l) * 6;
      drawButton(bx, 98, w, 13, B[i].k, B[i].l, fxOn() && A.fxBtn == B[i].id, C_FG);
      bx += w + 4;
    }
    if (msgOn()) txtS(6, 114, clip(A.msg, 38), A.msgColor, 1);
    else drawPlayKeys(114, false);
    drawNavKeys(124);
  }
  ui::flush();
}

// ---- Step Grid: every sound at once, for seeing the whole beat. ---------------------------------------------------------------------
void drawGrid() {
  cv.fillSprite(C_BG);
  drawHeader(true);
  const int head = eng.playing ? eng.lastStep.load() : -1;
  constexpr int X0 = 40, GY = 33, PITCH = 12, RH = 10;
  auto cx = [](int s) { return X0 + s * PITCH + (s / 4) * 2; };
  if (head >= 0) {
    cv.fillRect(cx(head) - 1, GY - 2, 12, RH * NUM_ROWS + 1, C_HEAD_BG);
    cv.fillTriangle(cx(head), 22, cx(head) + 9, 22, cx(head) + 4, 28, C_AMBER);
  }
  for (int b = 0; b < 4; b++)
    if (b * 4 != head) txtS(cx(b * 4) + 2, 23, String(b + 1), C_DIM, 1);  // beat numbers
  for (int r = 0; r < NUM_ROWS; r++) {
    const int y = GY + r * RH;
    const bool sel = r == A.row;
    const bool silent = muted || laneOff(r);
    if (sel) cv.fillRoundRect(0, y - 1, 39, 10, 3, C_LAV);
    txtS(2, y, ROWS[r].name, sel ? C_BG : C_DIM, 1);
    const uint16_t onCol = silent ? (sel ? C_LAV_DIM : C_MINT_DIM) : (sel ? C_LAV : C_MINT);
    for (int s = 0; s < NUM_STEPS; s++) {
      const int x = cx(s);
      if (cellOn(pat(), r, s)) {
        cv.fillRoundRect(x, y, 10, 8, 2, s == head ? C_AMBER : onCol);
      } else {
        cv.fillRoundRect(x, y, 10, 8, 2, C_EMPTY);
        cv.drawRoundRect(x, y, 10, 8, 2, s % 4 == 0 ? C_EDGE : C_LINE);
      }
    }
  }
  {
    const int x = cx(A.step), y = GY + A.row * RH;
    const uint16_t cc = fxOn() && A.fxStep ? A.fxCol : C_FG;
    cv.drawRoundRect(x - 2, y - 2, 14, 12, 3, cc);
    cv.drawRoundRect(x - 1, y - 1, 12, 10, 2, cc);
  }
  if (A.tour) {
    drawCoach(103);
  } else {
    if (msgOn()) txtS(6, 106, clip(A.msg, 38), A.msgColor, 1);
    else if (muted) txtS(6, 106, "Muted. Press M to turn sound back on.", C_AMBER, 1);
    else txtS(6, 106, clip(stateLine(), 38), C_FG, 1);
    drawPlayKeys(116, true);
    drawNavKeys(125);
  }
  ui::flush();
}

// ---- sound screen (advanced settings) ---------------------------------------------------------------------------------------------
constexpr int NUM_SET = 7;
const char *const SET_NAME[NUM_SET] = {"Wave shape", "Brightness", "Bite", "Sweep", "Ring time", "Level", "This sound"};
const char *const WAVE_LONG[4] = {"Saw", "Square", "Triangle", "Sine"};
const char *const WAVE_ABOUT[4] = {"Saw: buzzy and bright.", "Square: hollow, retro-game sound.", "Triangle: soft and mellow.", "Sine: smooth and pure."};
const char *const SET_ABOUT[NUM_SET] = {"", "Low = soft and dull. High = sharp.", "Adds an edgy, wobbly quality.", "How much the sound opens up per note.", "How long each note keeps sounding.", "How loud this sound is in the mix.", "Muted sounds stay in the grid."};

void drawBar(int x, int y, int w, int h, float v, uint16_t col) {
  if (v < 0) v = 0;
  if (v > 1) v = 1;
  cv.drawRect(x, y, w, h, C_EDGE);
  cv.fillRect(x + 1, y + 1, (int)((w - 2) * v), h - 2, col);
}

void drawTune() {
  cv.fillSprite(C_BG);
  drawHeader(false);
  const int r = A.row;
  const uint16_t col = C_LAV;
  txt(4, 15, String("TUNE THE SOUND: ") + ROWS[r].name, col);
  if (!isDrumRow(r)) {
    const int t = r - NUM_DRUMS;
    const SynthParams &p = eng.song.synth[t];
    float vals[NUM_SET] = {0, p.cutoff, p.reso, p.envAmt, (p.ampDecRate - DEC_MIN) / (DEC_MAX - DEC_MIN), p.volume, 0};
    int y = 27;
    for (int i = 0; i < NUM_SET; i++) {
      const bool sel = i == A.soundSel;
      if (sel) cv.fillRect(0, y - 1, 142, 10, C_PANEL);
      txt(7, y, SET_NAME[i], sel ? C_FG : C_DIM);
      if (i == 0) {
        txt(72, y, WAVE_LONG[p.waveform % W_COUNT], col);
      } else if (i == 6) {
        txt(72, y, eng.song.synthMute[t] ? "MUTED" : "playing", eng.song.synthMute[t] ? C_WARN : C_OK);
      } else {
        drawBar(72, y, 66, 7, vals[i], col);
      }
      if (sel) txt(0, y, ">", C_KEY);
      y += 10;
    }
    String about = A.soundSel == 0 ? String(WAVE_ABOUT[p.waveform % W_COUNT]) : String(SET_ABOUT[A.soundSel]);
    txt(2, 98, clip(about, 39), C_FG);
    // live shape and levels on the right
    const int sx = 150, sy = 15, sw = 86, sh = 44;
    cv.drawRect(sx, sy, sw, sh, C_EDGE);
    const int midY = sy + sh / 2;
    cv.drawFastHLine(sx, midY, sw, C_LINE);
    uint16_t head = eng.scopeHead.load(std::memory_order_acquire);
    for (int i = 1; i < sw; i++) {
      float a = eng.scope[(uint16_t)(head - sw + i - 1) % SCOPE_LEN], b = eng.scope[(uint16_t)(head - sw + i) % SCOPE_LEN];
      int y1 = constrain(midY - (int)(a * (sh / 2 - 2)), sy + 1, sy + sh - 2), y2 = constrain(midY - (int)(b * (sh / 2 - 2)), sy + 1, sy + sh - 2);
      cv.drawLine(sx + i - 1, y1, sx + i, y2, col);
    }
    txt(sx, sy + sh + 3, eng.playing ? "live shape" : "Enter: hear", C_DIM);
  } else {
    txt(4, 29, "Drums have one built-in sound each,", C_FG);
    txt(4, 39, "so there is nothing to tune here.", C_FG);
    txt(4, 55, String("All drums: ") + (eng.song.drumMute ? "MUTED" : "playing"), eng.song.drumMute ? C_WARN : C_OK);
    txt(4, 65, "(, / turns them on or off)", C_DIM);
    txt(4, 81, "To tune a sound, go back (Esc) and", C_DIM);
    txt(4, 90, "pick Bass, Lead or Bell with ; .", C_DIM);
  }
  if (A.row >= NUM_DRUMS) {
    const int x = keyHint(2, 105, "; .", "pick a setting");
    keyHint(x, 105, ", /", "change it");
  }
  const int x = keyHint(2, 114, "Enter", "hear it");
  keyHint(x, 114, "Space", "play/stop");
  cv.fillRect(0, 124, SCREEN_W, 11, C_PANEL);
  keyHint(2, 126, "Esc", "back to the beat");
  ui::flush();
}

// ---- controls guide ---------------------------------------------------------------------------------------------------------------------
void drawHelp() {
  cv.fillSprite(C_BG);
  drawHeader(false);
  static const char *const K1[8] = {"Space", "; .", ", /", "Enter", "- =", "9 0", "M", "C"};
  static const char *const D1[8] = {"play / stop", "pick a sound (up / down)", "move along the steps", "step on / off", "tempo slower / faster (BPM)", "volume down / up", "mute everything", "choose a sound from a list"};
  static const char *const K2[8] = {"S", "O", "N", "Tab", "T", "[ ]", "A G P", "Esc Opt"};
  static const char *const D2[8] = {"save with a name (8 slots)", "My Beats: find, preview, open", "new: pick a starter beat", "step grid / back to focus", "tune a sound (advanced)", "change a melody note", "accent, glide, part A-D", "leave; unsaved work is kept"};
  const bool p2 = A.helpPage == 1;
  txt(3, 17, p2 ? "SAVING AND MORE   (2/2)" : "THE KEYS   (1/2)", C_LAV);
  txt(190, 17, ", / flip", C_DIM);
  int y = 29;
  for (int i = 0; i < 8; i++) {
    txt(3, y, p2 ? K2[i] : K1[i], C_KEY);
    txt(66, y, p2 ? D2[i] : D1[i], C_FG);
    y += 11;
  }
  cv.fillRect(0, 124, SCREEN_W, 11, C_PANEL);
  int fx = keyHint(2, 126, "Esc", "back");
  fx = keyHint(fx, 126, ", /", "flip page");
  keyHint(fx, 126, "Enter", "walkthrough");
  ui::flush();
}

void drawScreen() {
  int on = 0;
  for (int r = 0; r < NUM_ROWS; r++)
    for (int s = 0; s < NUM_STEPS; s++) on += cellOn(pat(), r, s);
  String nm = eng.song.name;
  nm.replace(",", ";");
  nm.replace("=", ":");
  static const char *const VN[4] = {"focus", "grid", "tune", "help"};
  ui::setDetail(String("view=") + VN[A.view] + ",row=" + ROWS[A.row].name + ",step=" + (A.step + 1) + ",on=" + on + ",play=" + (int)eng.playing + ",head=" + (int)eng.lastStep.load() + ",bpm=" + (int)eng.song.bpm +
                ",vol=" + (int)volLevel + ",mute=" + (int)muted + ",dirty=" + (int)A.dirty + ",slot=" + A.slot + ",draft=" + (int)A.draft + ",tour=" + (int)A.tour + ",store=" + (int)A.storageOk +
                ",part=" + (char)('A' + eng.curPattern.load() % NUM_PATTERNS) + ",set=" + (int)A.soundSel + ",name=" + nm);
  switch (A.view) {
    case V_FOCUS: drawFocus(); break;
    case V_GRID: drawGrid(); break;
    case V_TUNE: drawTune(); break;
    case V_HELP: drawHelp(); break;
  }
}

// ---- dialogs: New, Open, Save, leave --------------------------------------------------------------------------------------------------
String slotLabel(int i) {
  const SlotInfo &s = A.info[i];
  if (!s.exists) return "(empty)";
  if (s.res != LoadResult::Ok) return String("damaged: ") + loadResultText(s.res);
  return s.name[0] ? String(s.name) : String("(no name)");
}

bool storageGuard(const char *what) {
  if (A.storageOk) return true;
  ui::message("Storage not available", String("The deck's own storage is not ready, so you cannot ") + what +
                                           ". Beats still play and edit fine; they just will not be kept. (Beats are kept inside the deck, so no SD card is involved.) Settings > Storage can reset it.",
              ui::WARN);
  return false;
}

// One screen for saving: type the name, pick one of the 8 slots. Returns true with `slot` and `name` set, false if cancelled.
bool saveScreen(int &slot, String &name) {
  scanSlots();
  slot = A.slot >= 0 ? A.slot : 0;
  if (A.slot < 0)
    for (int i = 0; i < NUM_SLOTS; i++)
      if (!A.info[i].exists) { slot = i; break; }
  name = eng.song.name[0] ? String(eng.song.name) : String("My beat");
  while (true) {
    ui::setScreen("tracker");
    ui::setDetail(String("view=save,sel=") + (slot + 1) + ",len=" + name.length() + ",used=" + (int)A.info[slot].exists);
    cv.fillScreen(ui::BG);
    ui::header("SAVE YOUR BEAT");
    ui::text(8, 20, "NAME", ui::DIM);
    ui::textRight(232, 20, String(name.length()) + "/" + NAME_LEN, ui::DIM);
    cv.fillRoundRect(6, 30, 228, 24, 5, ui::PANEL);
    cv.drawRoundRect(6, 30, 228, 24, 5, ui::ACC);
    ui::text(14, 34, name + "_", ui::FG, 2);
    ui::text(8, 62, "SLOT", ui::DIM);
    for (int i = 0; i < NUM_SLOTS; i++) {
      const int x = 10 + i * 28, y = 72;
      const bool used = A.info[i].exists;
      if (used) cv.fillRoundRect(x, y, 24, 22, 3, ui::GAME);
      else cv.drawRoundRect(x, y, 24, 22, 3, ui::LINE);
      ui::text(x + 6, y + 3, String(i + 1), used ? ui::BG : ui::DIM, 2);
      if (i == slot) {
        cv.drawRoundRect(x - 3, y - 3, 30, 28, 4, ui::FG);
        cv.drawRoundRect(x - 2, y - 2, 28, 26, 3, ui::FG);
      }
    }
    if (A.info[slot].exists)
      ui::text(8, 102, clip(String("Slot ") + (slot + 1) + " holds \"" + slotLabel(slot) + "\". Saving replaces it.", 38), ui::WARN);
    else
      ui::text(8, 102, String("Slot ") + (slot + 1) + " is empty.", ui::FG);
    ui::text(8, 112, "Kept on this deck. No account needed.", ui::DIM);
    ui::footer("Enter save  Tab slot  Esc back");
    ui::flush();
    ui::Key k;
    while (!ui::pollKey(k)) delay(8);  // raw keys: ; . , / are ordinary characters in a name
    if (k.t == ui::Key::Esc || k.t == ui::Key::Home) {
      if (k.t == ui::Key::Home) ui::injectKey(k);
      return false;
    }
    if (k.t == ui::Key::Tab || k.t == ui::Key::Right) slot = (slot + 1) % NUM_SLOTS;
    else if (k.t == ui::Key::Left) slot = (slot + NUM_SLOTS - 1) % NUM_SLOTS;
    else if (k.t == ui::Key::Back) { if (name.length()) name.remove(name.length() - 1); }
    else if (k.t == ui::Key::Char) { if ((unsigned char)k.c >= 0x20 && (unsigned char)k.c < 0x7F && (int)name.length() < NAME_LEN) name += k.c; }
    else if (k.t == ui::Key::Enter) {
      if (!name.length()) name = "My beat";
      const SlotInfo &si = A.info[slot];
      if (si.exists) {
        const String ow = String("Replace slot ") + (slot + 1) + "?";
        if (!ui::confirm(ow.c_str(), String("Slot ") + (slot + 1) + " already holds " + (si.res == LoadResult::Ok ? String("\"") + si.name + "\"" : String("a damaged file")) + ". Replace it with this beat?")) continue;
      }
      return true;
    }
  }
}

// Save into a slot the user picks. Returns true only if the beat was written and verified.
bool doSaveFlow() {
  if (!storageGuard("save beats")) return false;
  int slot = 0;
  String name;
  if (!saveScreen(slot, name)) return false;
  sanitizeName(name.c_str(), eng.song.name);
  String err;
  if (!saveSlotFile(slot, err, eng.song)) {
    ui::message("Could not save", String("The beat was not saved because ") + err + ". Nothing is lost: it is still here and you can try again, maybe in another slot.", ui::BAD);
    return false;
  }
  A.slot = slot;
  A.dirty = false;
  A.draft = false;
  removeDraft();
  ui::beep(ui::Beep::Ok);
  say(String("Saved \"") + eng.song.name + "\" in My Beats #" + (slot + 1), C_OK);
  return true;
}

// Before something replaces the current beat: true = go ahead.
bool guardUnsaved(const char *why) {
  if (!A.dirty) return true;
  static const char *const O[3] = {"Save it first", "Discard changes", "Cancel"};
  (void)why;  // the title has no room for it
  int c = ui::menu("UNSAVED CHANGES", O, 3, 0, ui::Tag::None, nullptr, "; . pick  Ent select  Esc cancel");
  if (c == 0) return doSaveFlow();
  return c == 1;
}

void startFresh(int starter) {
  eng.playing = false;
  loadStarter(eng.song, starter);
  eng.curPattern = 0;
  A.slot = -1;
  A.step = 0;
  A.dirty = false;
  A.draft = false;
  removeDraft();
  A.redraw = true;
}

void doNew() {
  int sel = 1;
  while (true) {
    ui::setScreen("tracker");
    ui::setDetail(String("view=new,sel=") + (sel + 1));
    cv.fillScreen(ui::BG);
    ui::header("NEW BEAT: PICK A STARTER");
    for (int i = 0; i < NUM_STARTERS; i++) {
      const int y = 18 + i * 13;
      const bool s = i == sel;
      if (s) {
        cv.fillRoundRect(3, y - 2, 234, 13, 2, ui::ACC_BG);
        cv.fillRect(3, y, 2, 9, ui::ACC);
      }
      ui::text(10, y, starterName(i), s ? ui::ACC : ui::FG);
    }
    ui::text(4, 90, clip(starterBlurb(sel), 39), ui::FG);
    ui::text(4, 106, "You can change every step afterwards.", ui::DIM);
    ui::footer("; . pick  Ent start  Esc cancel");
    ui::flush();
    ui::Key k;
    while (!ui::pollNav(k)) delay(8);
    if (k.t == ui::Key::Up) sel = sel > 0 ? sel - 1 : NUM_STARTERS - 1;
    else if (k.t == ui::Key::Down) sel = sel < NUM_STARTERS - 1 ? sel + 1 : 0;
    else if (k.t == ui::Key::Esc || k.t == ui::Key::Home) return;
    else if (k.t == ui::Key::Enter) break;
  }
  if (!guardUnsaved("starting a new one")) return;
  startFresh(sel);
  say(String("New beat: ") + starterName(sel) + ". SPACE plays it.", C_OK);
}

// ---- My Beats: find, preview, open, rename and delete saved beats --------------------------------------------------------------------------
// While a beat is previewed it is loaded into the engine in place of the one being edited; the editor's own beat is kept in
// `backupSong` and put back on every way out of the list, so previewing never replaces or loses current work.
Song backupSong, listSong;
uint8_t backupPattern = 0;
bool swapped = false, previewing = false;

void restoreWork() {
  eng.playing = false;
  previewing = false;
  if (swapped) {
    delay(50);  // let the audio task see "stopped" before the song under it changes
    eng.song = backupSong;
    eng.curPattern = backupPattern;
    swapped = false;
  }
}
bool startPreview(int slot) {
  LoadResult why = LoadResult::Ok;
  if (readSlot(slot, listSong, why) != Rd::Ok) return false;
  eng.playing = false;
  delay(50);
  if (!swapped) {
    backupSong = eng.song;
    backupPattern = eng.curPattern.load();
    swapped = true;
  }
  eng.song = listSong;
  eng.curPattern = 0;
  eng.playing = true;
  previewing = true;
  return true;
}

int beatIndex(int *idx) {  // the slots that hold something, in slot order
  int n = 0;
  for (int i = 0; i < NUM_SLOTS; i++)
    if (A.info[i].exists) idx[n++] = i;
  return n;
}
String beatName(int slot) {
  const SlotInfo &s = A.info[slot];
  if (s.res != LoadResult::Ok) return "Unreadable";
  return s.name[0] ? String(s.name) : String("(no name)");
}

void drawMyBeats(const int *idx, int n, int pos, int top) {
  cv.fillSprite(C_BG);
  txtS(6, 3, "MY BEATS", C_FG, 2);
  if (previewing) {
    const bool mute = muted;
    cv.fillRoundRect(108, 3, 84, 14, 7, mute ? C_BG : C_MINT);
    if (mute) cv.drawRoundRect(108, 3, 84, 14, 7, C_AMBER);
    cv.fillTriangle(114, 6, 114, 13, 121, 9, mute ? C_AMBER : C_BG);
    txtS(126, 6, mute ? "MUTED" : "PREVIEW", mute ? C_AMBER : C_BG, 1);
  }
  if (n > 0) {
    const String where = String(pos + 1) + " of " + n;
    txtS(234 - textW(where, 1), 7, where, C_FG, 1);
  }
  cv.drawFastHLine(0, 20, SCREEN_W, C_LINE);
  if (n == 0) {
    txtS(18, 30, "Nothing saved yet", C_FG, 2);
    txtS(12, 56, "Make a beat, then press S to save it.", C_DIM, 1);
    txtS(12, 67, "Saved beats will show up here.", C_DIM, 1);
    txtS(12, 86, "They are kept inside the deck itself,", C_DIM, 1);
    txtS(12, 96, "so no SD card is needed.", C_DIM, 1);
    keyHint(6, 119, "Esc", "back");
    ui::flush();
    return;
  }
  for (int i = 0; i < 4 && top + i < n; i++) {
    const int k = top + i, slot = idx[k], y = 24 + i * 20;
    const bool sel = k == pos, bad = A.info[slot].res != LoadResult::Ok;
    if (sel) {
      cv.fillRoundRect(4, y, 222, 18, 4, C_PANEL);
      cv.drawRoundRect(4, y, 222, 18, 4, C_LAV);
      cv.drawRoundRect(5, y + 1, 220, 16, 3, C_LAV);
    }
    txtS(11, y + 6, String(slot + 1), sel ? C_LAV : C_DIM, 1);
    txtS(24, y + 1, clip(beatName(slot), 12), bad ? C_AMBER : (sel ? C_FG : C_DIM), 2);
    const String tempo = bad ? String("damaged") : String((int)A.info[slot].bpm) + " BPM";
    txtS(220 - textW(tempo, 1), y + 6, tempo, bad ? C_AMBER : (sel ? C_FG : C_DIM), 1);
  }
  if (top > 0) cv.fillTriangle(229, 36, 237, 36, 233, 30, C_DIM);
  if (top + 4 < n) cv.fillTriangle(229, 90, 237, 90, 233, 96, C_DIM);
  int x = keyHint(6, 108, "; .", "move");
  x = keyHint(x, 108, "Space", previewing ? "stop" : "preview");
  keyHint(x, 108, "Enter", "open");
  x = keyHint(6, 119, "A", "rename / delete");
  keyHint(x, 119, "Esc", "back");
  ui::flush();
}

// The separate actions menu. Returns true if the list changed.
bool beatActions(int slot) {
  static const char *const O[3] = {"Rename", "Delete", "Back to the list"};
  const int c = ui::menu("BEAT ACTIONS", O, 3, 0, ui::Tag::None, nullptr, "; . pick  Ent select  Esc back");
  const bool bad = A.info[slot].res != LoadResult::Ok;
  if (c == 0) {
    if (bad) {
      ui::message("Cannot rename", "This file is unreadable, so it cannot be renamed. You can delete it from Actions.", ui::WARN);
      return false;
    }
    LoadResult why = LoadResult::Ok;
    if (readSlot(slot, listSong, why) != Rd::Ok) {
      ui::message("Cannot rename", "The beat could not be read from storage. Nothing was changed.", ui::BAD);
      return false;
    }
    String name = listSong.name;
    if (!ui::textInput("RENAME BEAT", "Up to 12 letters or numbers:", name, NAME_LEN)) return false;
    if (!name.length()) name = "My beat";
    sanitizeName(name.c_str(), listSong.name);
    char tmp[32], fin[32];
    String err;
    if (!slotTmpPath(slot, tmp, sizeof tmp) || !slotPath(slot, fin, sizeof fin) || !saveFile(fin, tmp, err, listSong)) {
      ui::message("Could not rename", String("The beat keeps its old name because ") + (err.length() ? err : String("the file could not be written")) + ".", ui::BAD);
      return false;
    }
    if (A.slot == slot) std::strncpy(eng.song.name, listSong.name, NAME_LEN);  // the beat open in the editor keeps matching its file
    return true;
  }
  if (c == 1) {
    const String t = String("Delete \"") + beatName(slot) + "\"?";
    if (!ui::confirm(t.c_str(), "This removes the saved beat for good. It cannot be undone.", "Ent delete  Esc keep it")) return false;
    char p[32], t2[32];
    slotPath(slot, p, sizeof p);
    slotTmpPath(slot, t2, sizeof t2);
    LittleFS.remove(p);
    if (LittleFS.exists(t2)) LittleFS.remove(t2);
    if (A.slot == slot) {  // the editor still holds this beat, but it is no longer saved anywhere
      A.slot = -1;
      A.dirty = true;
    }
    return true;
  }
  return false;
}

// Returns true if a beat was opened (the editor then shows it straight away).
bool myBeats() {
  if (!storageGuard("show saved beats")) return false;
  eng.playing = false;  // stop the editor's own playback; the list plays only what you ask it to preview
  scanSlots();
  int idx[NUM_SLOTS];
  int n = beatIndex(idx);
  int pos = 0;
  if (A.slot >= 0)  // start on the beat just saved or opened
    for (int k = 0; k < n; k++)
      if (idx[k] == A.slot) pos = k;
  while (true) {
    const int top = n <= 4 ? 0 : constrain(pos - 1, 0, n - 4);
    ui::setScreen("tracker");
    String shown = n ? beatName(idx[pos]) : String("");
    shown.replace(",", ";");
    shown.replace("=", ":");
    ui::setDetail(String("view=mybeats,sel=") + (n ? pos + 1 : 0) + ",of=" + n + ",slot=" + (n ? idx[pos] : -1) + ",bpm=" + (n ? (int)A.info[idx[pos]].bpm : 0) + ",prev=" + (int)previewing + ",cur=" + A.slot + ",name=" + shown);
    drawMyBeats(idx, n, pos, top);
    ui::Key k;
    while (!ui::pollNav(k)) delay(8);
    if (k.t == ui::Key::Esc || k.t == ui::Key::Home) {
      restoreWork();
      return false;  // a pending Opt / G0 is picked up by the tracker's main loop
    }
    if (n == 0) continue;
    const int slot = idx[pos];
    if (k.t == ui::Key::Up || k.t == ui::Key::Down) {
      pos = k.t == ui::Key::Up ? (pos > 0 ? pos - 1 : n - 1) : (pos < n - 1 ? pos + 1 : 0);
      if (previewing && !startPreview(idx[pos])) previewing = false;  // keep playing as you browse
    } else if (k.t == ui::Key::Char && k.c == ' ') {
      if (previewing) {
        eng.playing = false;
        previewing = false;
      } else if (!startPreview(slot)) {
        ui::message("Cannot preview", "This beat could not be read, so it cannot be played. Your other beats are fine.", ui::WARN);
      }
    } else if (k.t == ui::Key::Char && (k.c == 'm' || k.c == 'M')) {
      muted = !muted;
      applyVolume();
    } else if (k.t == ui::Key::Char && (k.c == 'a' || k.c == 'A')) {
      restoreWork();
      if (beatActions(slot)) {
        scanSlots();
        n = beatIndex(idx);
        if (pos >= n) pos = n ? n - 1 : 0;
        if (n)
          for (int j = 0; j < n; j++)
            if (idx[j] == slot) pos = j;
      }
    } else if (k.t == ui::Key::Enter) {
      restoreWork();
      LoadResult why = LoadResult::Ok;
      if (A.info[slot].res != LoadResult::Ok) {
        ui::message("Cannot open this beat", String("The file in slot ") + (slot + 1) + " is unreadable (" + loadResultText(A.info[slot].res) + "). Your current work is untouched and your other beats are fine. Use A to delete it.", ui::WARN);
        continue;
      }
      if (!guardUnsaved("opening another")) continue;  // Cancel: stay in the list
      const Rd r = readSlot(slot, listSong, why);
      if (r != Rd::Ok) {
        ui::message("Could not open", String("Slot ") + (slot + 1) + " could not be read from storage. Your current work is unchanged.", ui::BAD);
        scanSlots();
        n = beatIndex(idx);
        if (pos >= n) pos = n ? n - 1 : 0;
        continue;
      }
      eng.playing = false;
      eng.song = listSong;
      eng.curPattern = 0;
      A.slot = slot;
      A.step = 0;
      A.dirty = false;
      A.draft = false;
      removeDraft();
      say(String("Opened \"") + listSong.name + "\"", C_OK);
      return true;
    }
  }
}

// Esc: ask. Opt / G0: never lose work, keep a draft and go. Returns true when the tracker should close.
bool leave(bool viaHome) {
  if (!A.dirty) return true;
  if (viaHome) {
    String err;
    if (saveDraft(err)) {
      ui::toast("Your unsaved beat is kept as a draft. Open the tracker to carry on.", 8, 6000);
      return true;
    }
    return ui::confirm("Beat could not be kept", String("Your edits could not be kept because ") + err + ". Leave and lose them?", "Ent leave  Esc stay and keep editing");
  }
  static const char *const O[4] = {"Save it", "Leave, keep draft", "Discard and leave", "Keep editing"};
  int c = ui::menu("UNSAVED CHANGES", O, 4, 0, ui::Tag::None, nullptr, "; . pick  Ent select  Esc keep editing");
  if (c == 0) return doSaveFlow();
  if (c == 1) {
    String err;
    if (saveDraft(err)) {
      ui::toast("Your unsaved beat is kept as a draft. Open the tracker to carry on.", 8, 6000);
      return true;
    }
    ui::message("Could not keep a draft", String("Your edits could not be kept because ") + err + ". Stay and save them in a slot instead.", ui::BAD);
    return false;
  }
  if (c == 2) {
    removeDraft();
    return true;
  }
  return false;
}

// ---- input ---------------------------------------------------------------------------------------------------------------------------------
void previewRow(int r) {
  if (isDrumRow(r)) {
    eng.requestPreview(NUM_SYNTHS + r, 0, 0);
  } else {
    const SynthCell &c = A.lastNote[r - NUM_DRUMS];
    eng.requestPreview(r - NUM_DRUMS, c.note, c.octave);
  }
}

// "C": every sound in a list with a line about each. Moving the highlight plays the sound, so you hear it before you pick it.
void chooseSound() {
  int sel = A.row;
  while (true) {
    ui::setScreen("tracker");
    ui::setDetail(String("view=choose,sel=") + (sel + 1));
    cv.fillScreen(ui::BG);
    ui::header("CHOOSE A SOUND");
    const int top = constrain(sel - 2, 0, NUM_ROWS - 5);
    for (int i = 0; i < 5; i++) {
      const int r = top + i, y = 23 + i * 18;
      const bool on = r == sel;
      if (on) {
        cv.fillRoundRect(3, y - 2, 234, 17, 3, ui::ACC_BG);
        cv.fillRect(3, y, 2, 13, ui::ACC);
      }
      ui::text(14, y, ROWS[r].name, on ? ui::ACC : ui::FG, 2);
      ui::text(104, y + 4, ROWS[r].blurb, ui::DIM);
      if (r == A.row) cv.fillCircle(226, y + 6, 3, ui::ACC);  // the sound you are editing now
    }
    if (top > 0) cv.fillTriangle(232, 20, 238, 20, 235, 16, ui::DIM);
    if (top + 5 < NUM_ROWS) cv.fillTriangle(232, 112, 238, 112, 235, 116, ui::DIM);
    ui::footer("; . hear it  Enter use it  Esc back");
    ui::flush();
    ui::Key k;
    while (!ui::pollNav(k)) delay(8);
    if (k.t == ui::Key::Up || k.t == ui::Key::Down) {
      sel = k.t == ui::Key::Up ? (sel > 0 ? sel - 1 : NUM_ROWS - 1) : (sel < NUM_ROWS - 1 ? sel + 1 : 0);
      previewRow(sel);
    } else if (k.t == ui::Key::Enter) {
      A.row = (uint8_t)sel;
      return;
    } else if (k.t == ui::Key::Esc || k.t == ui::Key::Home) {
      return;
    }
  }
}

void toggleStep() {
  const int r = A.row, s = A.step;
  const uint8_t cp = eng.curPattern.load() % NUM_PATTERNS;
  const bool wasOn = cellOn(pat(), r, s);
  if (isDrumRow(r)) {
    toggleDrum(eng.song, cp, s, r);
    if (!wasOn) previewRow(r);
    say(String(ROWS[r].name) + (wasOn ? " removed from step " : " added to step ") + (s + 1), wasOn ? C_DIM : C_MINT);
  } else {
    const int t = r - NUM_DRUMS;
    if (wasOn) {
      clearCell(eng.song, cp, t, s, 4);
      say(String(ROWS[r].name) + " removed from step " + (s + 1), C_DIM);
    } else {
      const SynthCell &n = A.lastNote[t];
      setNote(eng.song, cp, t, s, n.note, n.octave);
      previewRow(r);
      char nb[8];
      noteLabel(n.note, n.octave, nb);
      say(String(ROWS[r].name) + " " + nb + " added to step " + (s + 1), C_MINT);
    }
  }
  touch();
  startFx(-1, true, false, wasOn ? C_AMBER : C_MINT);  // the cursor flashes mint for "added" and amber for "removed"
  tourEvent(EV_TOGGLE);
}

void changeNote(int semis) {
  if (isDrumRow(A.row)) {
    say("Drums have no notes. Try Bass or Lead.", C_WARN);
    return;
  }
  const int t = A.row - NUM_DRUMS;
  SynthCell &c = pat().synth[t][A.step];
  if (c.note == TN_EMPTY) {
    say("Turn this step on first (Enter).", C_WARN);
    return;
  }
  if (!transposeCell(c, semis)) {
    say("That is as far as the note can go.", C_WARN);
    return;
  }
  A.lastNote[t] = {c.note, c.octave, false, false};
  eng.requestPreview(t, c.note, c.octave);
  char nb[8];
  noteLabel(c.note, c.octave, nb);
  say(String(ROWS[A.row].name) + " step " + (A.step + 1) + " is now " + nb, C_MINT);
  touch();
}

void setSpeed(int delta) {
  int b = (int)eng.song.bpm + delta;
  b = constrain(b, BPM_MIN, BPM_MAX);
  eng.song.bpm = (uint16_t)b;
  say(String("Tempo ") + b + " BPM, " + (delta > 0 ? "faster" : "slower"), C_MINT);
  touch();
  startFx(1, false, true, C_MINT);
  tourEvent(EV_SPEED);
}

void setVolume(int delta) {
  volLevel = (uint8_t)constrain((int)volLevel + delta, 0, 10);
  if (volLevel > 0) muted = false;
  applyVolume();
  say(String("Volume ") + (int)volLevel + " of 10", C_MINT);
  startFx(2, false, false, C_MINT);
}

float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }

void adjustSetting(int dir) {  // Sound screen: , / change the selected setting
  if (isDrumRow(A.row)) {
    eng.song.drumMute = !eng.song.drumMute;
    say(eng.song.drumMute ? "Drums muted" : "Drums playing", eng.song.drumMute ? C_WARN : C_OK);
    touch();
    return;
  }
  const int t = A.row - NUM_DRUMS;
  SynthParams &p = eng.song.synth[t];
  switch (A.soundSel) {
    case 0: p.waveform = (uint8_t)((p.waveform + W_COUNT + dir) % W_COUNT); break;
    case 1: p.cutoff = clamp01(p.cutoff + dir * 0.05f); break;
    case 2: p.reso = clamp01(p.reso + dir * 0.05f); break;
    case 3: p.envAmt = clamp01(p.envAmt + dir * 0.05f); break;
    case 4: p.ampDecRate = constrain(p.ampDecRate + dir * 0.00005f, DEC_MIN, DEC_MAX); break;
    case 5: p.volume = clamp01(p.volume + dir * 0.05f); break;
    case 6: eng.song.synthMute[t] = !eng.song.synthMute[t]; break;
    default: break;
  }
  const SynthCell &n = A.lastNote[t];
  eng.requestPreview(t, n.note, n.octave);  // hear what you just changed
  touch();
}

void moveCursor(int dRow, int dStep) {
  if (dRow) {
    int r = (int)A.row + dRow;
    A.row = (uint8_t)(r < 0 ? NUM_ROWS - 1 : r >= NUM_ROWS ? 0 : r);
    if (A.view == V_FOCUS) {
      previewRow(A.row);  // hear the sound you just picked; its name and description are on the card
      A.msg = "";
    } else {
      say(String(ROWS[A.row].name) + ": " + (ROWS[A.row].blurb + 4), C_LAV);  // "Kick: low thump." (skips the leading "The ")
    }
  }
  if (dStep) {
    int s = (int)A.step + dStep;
    A.step = (uint8_t)(s < 0 ? NUM_STEPS - 1 : s >= NUM_STEPS ? 0 : s);
    A.msg = "";
  }
  A.redraw = true;
  tourEvent(EV_MOVE);
}

void togglePlay() {
  eng.playing = !eng.playing;
  say(eng.playing ? "Playing. SPACE stops it." : "Stopped. SPACE plays again.", eng.playing ? C_OK : C_WARN);
  if (eng.playing) tourEvent(EV_PLAY);
  A.redraw = true;
}

// returns true when the tracker should close
bool handleKey(const ui::Key &k) {
  using K = ui::Key;
  const bool isHome = k.t == K::Home;
  if (isHome) ui::clearHome();  // the dialogs below must stay usable; re-issued once we really leave
  char c = k.t == K::Char ? (char)std::tolower((unsigned char)k.c) : 0;
  int dRow = 0, dStep = 0;
  if (k.t == K::Up || c == ';') dRow = -1;
  else if (k.t == K::Down || c == '.') dRow = 1;
  else if (k.t == K::Left || c == ',') dStep = -1;
  else if (k.t == K::Right || c == '/') dStep = 1;

  if (k.t == K::Esc || isHome) {
    if (A.tour && !isHome) {  // Esc ends the walkthrough first
      A.tour = 0;
      say("Walkthrough skipped. H = all the keys.", C_INFO);
      return false;
    }
    if (!isHome && A.view != V_FOCUS) {
      A.view = V_FOCUS;
      A.redraw = true;
      return false;
    }
    if (!leave(isHome)) {
      A.redraw = true;
      return false;
    }
    if (isHome) ui::injectKey(k);  // carry on to the home screen (or the welcome screen after G0)
    return true;
  }

  // keys that mean the same on every screen
  if (c == ' ') { togglePlay(); return false; }
  if (c == '-') { setSpeed(-5); return false; }
  if (c == '=') { setSpeed(5); return false; }
  if (c == '9') { setVolume(-1); return false; }
  if (c == '0') { setVolume(1); return false; }
  if (c == 'm') {
    muted = !muted;
    applyVolume();
    say(muted ? "All sound muted. M turns it back on." : "Sound back on.", muted ? C_WARN : C_OK);
    return false;
  }
  if (k.t == K::Tab) {  // Sound Focus <-> Step Grid; from Tune or Help it just goes back to Focus
    A.view = A.view == V_FOCUS ? V_GRID : V_FOCUS;
    A.redraw = true;
    return false;
  }
  if (c == 't' && A.view != V_HELP) {  // the advanced settings for a sound
    A.view = A.view == V_TUNE ? V_FOCUS : V_TUNE;
    A.redraw = true;
    return false;
  }
  if (c == 'h') {
    A.view = A.view == V_HELP ? V_FOCUS : V_HELP;
    A.helpPage = 0;
    A.redraw = true;
    return false;
  }

  if (A.view == V_HELP) {
    if (dStep) A.helpPage = (uint8_t)(1 - A.helpPage);
    else if (k.t == K::Enter) {
      A.tour = 1;
      A.view = V_FOCUS;
    }
    A.redraw = true;
    return false;
  }

  if (A.view == V_TUNE) {
    if (dRow) {
      if (isDrumRow(A.row)) return false;
      A.soundSel = (uint8_t)((A.soundSel + NUM_SET + dRow) % NUM_SET);
      A.redraw = true;
    } else if (dStep) {
      adjustSetting(dStep);
    } else if (k.t == K::Enter) {
      previewRow(A.row);
    }
    return false;
  }

  // ---- Sound Focus and Step Grid ----
  if (dRow || dStep) { moveCursor(dRow, dStep); return false; }
  if (k.t == K::Enter) { toggleStep(); return false; }
  if (k.t == K::Back) {
    const char *nm = ROWS[A.row].name;
    if (ui::confirm((String("Clear all ") + nm + " steps").c_str(), String("Turn off every ") + nm + " step in part " + (char)('A' + eng.curPattern.load() % NUM_PATTERNS) + "?")) {
      for (int s = 0; s < NUM_STEPS; s++)
        if (cellOn(pat(), A.row, s)) {
          const int saveStep = A.step;
          A.step = (uint8_t)s;
          const uint8_t cp = eng.curPattern.load() % NUM_PATTERNS;
          if (isDrumRow(A.row)) toggleDrum(eng.song, cp, s, A.row);
          else clearCell(eng.song, cp, A.row - NUM_DRUMS, s, 4);
          A.step = (uint8_t)saveStep;
        }
      say(String("Cleared the ") + nm + " row", C_DIM);
      touch();
    }
    A.redraw = true;
    return false;
  }
  switch (c) {
    case '[': changeNote(-1); break;
    case ']': changeNote(1); break;
    case 'a':
      if (!isDrumRow(A.row) && cellOn(pat(), A.row, A.step)) {
        auto &x = pat().synth[A.row - NUM_DRUMS][A.step];
        x.accent = !x.accent;
        say(x.accent ? "Accent on: this note is louder" : "Accent off", C_WARN);
        touch();
      } else say("Accent is for Bass, Lead and Bell.", C_WARN);
      break;
    case 'g':
      if (!isDrumRow(A.row) && cellOn(pat(), A.row, A.step)) {
        auto &x = pat().synth[A.row - NUM_DRUMS][A.step];
        x.slide = !x.slide;
        say(x.slide ? "Glide on: slides into the next note" : "Glide off", C_INFO);
        touch();
      } else say("Glide is for Bass, Lead and Bell.", C_WARN);
      break;
    case 'p': {
      const uint8_t np = (uint8_t)((eng.curPattern.load() + 1) % NUM_PATTERNS);
      eng.curPattern = np;
      say(String("Part ") + (char)('A' + np) + " of 4. Each part is its own loop.", C_LAV);
      break;
    }
    case 'c': chooseSound(); A.redraw = true; break;
    case 'n': doNew(); A.redraw = true; break;
    case 'o': myBeats(); A.redraw = true; break;
    case 's': tourEvent(EV_SAVE); doSaveFlow(); A.redraw = true; break;
    default: break;
  }
  return false;
}

// "New here?" The first time ever (and never again once answered). Returns after setting A.tour if wanted.
void offerTour() {
  drawFocus();
  cv.fillRoundRect(14, 26, 212, 66, 6, C_PANEL);
  cv.drawRoundRect(14, 26, 212, 66, 6, C_LAV);
  txtS(24, 32, "MAKE A BEAT", C_LAV, 2);
  txtS(24, 52, "A starter beat is loaded.", C_FG, 1);
  txtS(24, 62, "Want a quick walkthrough?", C_FG, 1);
  keyHint(24, 76, "Enter", "show me");
  keyHint(120, 76, "Esc", "skip it");
  ui::setDetail("view=tour-offer");
  ui::flush();
  while (true) {
    ui::Key k;
    if (!ui::pollKey(k)) { delay(10); continue; }
    if (k.t == ui::Key::Enter) { A.tour = 1; break; }
    if (k.t == ui::Key::Esc || k.t == ui::Key::Home || k.t == ui::Key::Char) {
      if (k.t == ui::Key::Home) ui::injectKey(k);
      break;
    }
  }
  P.trkTour = true;  // asked once; H then Enter replays it
  prefsSave();
}

}  // namespace

void runTracker() {
  eng.init();
  A = App();
  A.storageOk = storage::flashOk();
  ui::setScreen("tracker");
  if (A.storageOk && !LittleFS.exists(DIR)) LittleFS.mkdir(DIR);

  if (!startAudio()) {
    stopAudio();
    ui::message("Tracker", "Could not start the audio output (speaker or audio task failed to start). Nothing was changed.", ui::BAD);
    return;
  }
  applyVolume();

  // Start from the unsaved draft left by an earlier visit, otherwise from the House starter.
  bool restored = false;
  if (A.storageOk) {
    char tmp[32], fin[32];
    if (draftTmpPath(tmp, sizeof tmp) && draftPath(fin, sizeof fin)) recoverTmp(tmp, fin);
    static Song t;
    LoadResult why = LoadResult::Ok;
    if (draftPath(fin, sizeof fin) && readPath(fin, t, why) == Rd::Ok) {
      eng.song = t;
      A.dirty = true;
      A.draft = true;
      restored = true;
    }
  }
  if (!restored) loadStarter(eng.song, 1);
  if (!A.storageOk) say("Storage off: you can play but not save.", C_WARN);
  else if (restored) say("Welcome back: unsaved beat restored.", C_OK);
  else say("Starter loaded. SPACE plays it.", C_OK);

  if (!P.trkTour) offerTour();

  uint8_t shownStep = 0xFF;
  uint32_t lastScope = 0;
  bool exitReq = false;
  while (!exitReq) {
    ui::Key k;
    while (!exitReq && ui::pollKey(k)) exitReq = handleKey(k);
    if (!exitReq && ui::homePending()) {  // Opt or G0 was pressed inside a dialog: honour it as soon as the dialog is closed
      ui::Key hk;
      hk.t = ui::Key::Home;
      exitReq = handleKey(hk);
    }
    if (exitReq) break;

    uint8_t ls = eng.lastStep.load();
    if ((A.view == V_FOCUS || A.view == V_GRID) && eng.playing && ls != shownStep) A.redraw = true;
    shownStep = ls;
    if (A.view == V_TUNE && eng.playing && millis() - lastScope > 60) {  // ~16 fps scope
      lastScope = millis();
      A.redraw = true;
    }
    if (A.msg.length() && (int32_t)(millis() - A.msgUntil) >= 0) {
      A.msg = "";
      A.redraw = true;
    }
    if (A.fxUntil && (int32_t)(millis() - A.fxUntil) >= 0) {  // a flash or lit button has run its 0.3 s
      A.fxUntil = 0;
      A.fxBtn = -1;
      A.fxStep = A.fxTempo = false;
      A.redraw = true;
    }
    if (A.redraw) {
      A.redraw = false;
      ui::setScreen("tracker");
      drawScreen();
    }
    delay(8);
  }
  stopAudio();
}
