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
  const char *what;  // shown for 3 s when you move onto the row (<= 38 chars)
  uint16_t col;
};
const Row ROWS[NUM_ROWS] = {
    {"Kick", "Kick: the bass drum, the beat's heart", 0xF800},
    {"Snare", "Snare: the crack on beats 2 and 4", 0xFFE0},
    {"Hi-hat", "Hi-hat: the ticking cymbal", 0x07E0},
    {"Clap", "Clap: a hand clap that adds punch", 0xF81F},
    {"Bass", "Bass: low notes. [ ] changes a note", 0x07FF},
    {"Lead", "Lead: melody. [ ] changes a note", 0xFD20},
    {"Bell", "Bell: soft high notes. [ ] = note", 0xBDFF},
};
constexpr uint16_t C_DIM = 0x7BEF, C_FAINT = 0x4208, C_LINE = 0x2104, C_OK = 0x07E0, C_WARN = 0xFD20, C_INFO = 0x07FF, C_KEY = 0xFFE0;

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
enum View : uint8_t { V_BEAT, V_SOUND, V_HELP };
struct SlotInfo {
  bool exists = false;
  LoadResult res = LoadResult::Ok;
  char name[NAME_LEN + 1] = {0};
};
struct App {
  View view = V_BEAT;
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
    if (r == Rd::Ok) std::strncpy(s.name, t.name, NAME_LEN);
  }
}

// Atomic save: write the temp file, read it back and compare, then rename over the final file.
bool saveFile(const char *fin, const char *tmp, String &err) {
  if (!LittleFS.exists(DIR) && !LittleFS.mkdir(DIR)) {
    err = "the folder could not be created";
    return false;
  }
  static uint8_t buf[FILE_LEN];
  size_t n = serialize(eng.song, buf, sizeof buf);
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
bool saveSlotFile(int slot, String &err) {
  char tmp[32], fin[32];
  if (!slotTmpPath(slot, tmp, sizeof tmp) || !slotPath(slot, fin, sizeof fin)) {
    err = "that slot does not exist";
    return false;
  }
  return saveFile(fin, tmp, err);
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
  return saveFile(fin, tmp, err);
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

void drawHeader() {
  const bool pl = eng.playing;
  if (pl) {
    cv.fillRect(0, 0, 58, 11, C_OK);
    cv.fillTriangle(3, 1, 3, 9, 10, 5, TFT_BLACK);  // play triangle
    txt(14, 2, "PLAYING", TFT_BLACK);
  } else {
    cv.fillRect(0, 0, 58, 11, 0xA000);
    cv.fillRect(3, 2, 7, 7, TFT_WHITE);  // stop square
    txt(14, 2, "STOPPED", TFT_WHITE);
  }
  txt(63, 2, String("Speed ") + (int)eng.song.bpm + " BPM", TFT_WHITE);
  if (muted) {
    cv.fillRect(145, 0, 33, 11, 0xA000);
    txt(147, 2, "MUTED", TFT_WHITE);
  } else {
    txt(147, 2, String("Vol ") + (int)volLevel, volLevel == 0 ? C_WARN : TFT_WHITE);
  }
  String nm = A.draft ? String("Draft") : String(eng.song.name[0] ? eng.song.name : "New beat");
  txt(182, 2, clip(nm, 8) + (A.dirty ? "*" : ""), A.dirty ? C_WARN : C_DIM);
  cv.drawFastHLine(0, 12, SCREEN_W, C_LINE);
}

String rowStateLine() {
  const int r = A.row, s = A.step;
  const bool on = cellOn(pat(), r, s);
  String head = String(ROWS[r].name) + ", step " + (s + 1) + ": ";
  if (isDrumRow(r)) return head + (on ? "ON. Enter turns it off." : "off. Enter turns it on.");
  if (!on) return head + "off. Enter adds a note.";
  const SynthCell &c = pat().synth[r - NUM_DRUMS][s];
  char nb[8];
  noteLabel(c.note, c.octave, nb);
  return head + nb + (c.accent ? " accent" : "") + (c.slide ? " glide" : "") + ". [ ] changes it.";
}

void drawCoach() {  // the walkthrough replaces the key legend while it is on
  static const char *const L1[5] = {"Press SPACE to play the starter beat.", "Move around the grid with ; . , /", "Press ENTER to add or remove a sound", "Press = to go faster, - to go slower.", "Press S to save your beat in a slot."};
  static const char *const L2[5] = {"Press SPACE again to stop it.", "(the keys with arrows printed on them)", "on the selected step. You will hear it.", "That is the Speed, in beats per minute.", "Esc leaves. H shows every key."};
  const int t = A.tour - 1;
  cv.fillRect(0, 94, SCREEN_W, 30, 0x0210);
  cv.drawRect(0, 94, SCREEN_W, 30, C_INFO);
  txt(3, 96, String("WALKTHROUGH ") + A.tour + "/5", C_INFO);
  txt(130, 96, "Esc = skip it", C_DIM);
  txt(3, 106, L1[t], TFT_WHITE);
  txt(3, 115, L2[t], C_DIM);
}

void drawBeat() {
  cv.fillSprite(TFT_BLACK);
  drawHeader();
  const bool pl = eng.playing;
  const int head = pl ? eng.lastStep.load() : -1;
  constexpr int GX = 41, GY = 22, PITCH = 12, RH = 10;
  auto cx = [&](int s) { return GX + s * PITCH + s / 4; };
  // part + step numbers
  txt(1, 14, String("Part ") + (char)('A' + eng.curPattern.load() % NUM_PATTERNS), C_DIM);
  for (int s = 0; s < NUM_STEPS; s++) {
    const int x = cx(s);
    if (s == head) {
      cv.fillTriangle(x + 1, 15, x + 10, 15, x + 5, 21, C_OK);  // play head marker
    } else if (s == A.step) {
      cv.fillRect(x - 1, 14, 13, 8, TFT_WHITE);
      txt(x + (s >= 9 ? 0 : 3), 14, String(s + 1), TFT_BLACK);
    } else if (s % 4 == 0) {
      txt(x + (s >= 9 ? 0 : 3), 14, String(s + 1), C_DIM);
    } else {
      cv.drawPixel(x + 5, 18, C_FAINT);
    }
  }
  // play head column tint
  if (head >= 0) cv.fillRect(cx(head) - 1, GY - 1, 13, RH * NUM_ROWS, 0x0320);
  const bool mutedAll = muted;
  for (int r = 0; r < NUM_ROWS; r++) {
    const int y = GY + r * RH;
    bool off = r < NUM_DRUMS ? eng.song.drumMute : eng.song.synthMute[r - NUM_DRUMS];
    uint16_t col = (off || mutedAll) ? C_FAINT : ROWS[r].col;
    if (r == A.row) {
      cv.fillRect(0, y, 40, 9, ROWS[r].col);
      txt(2, y + 1, ROWS[r].name, TFT_BLACK);
    } else {
      txt(2, y + 1, ROWS[r].name, off ? C_FAINT : ROWS[r].col);
    }
    for (int s = 0; s < NUM_STEPS; s++) {
      const int x = cx(s);
      const bool on = cellOn(pat(), r, s);
      const bool hit = on && s == head;
      if (on) {
        cv.fillRect(x, y, 11, 9, hit ? TFT_WHITE : col);
        cv.fillRect(x + 4, y + 3, 3, 3, TFT_BLACK);  // dot: "on" is a filled box with a dot, "off" is an empty box
      } else {
        cv.drawRect(x, y, 11, 9, s % 4 == 0 ? 0x6B4D : C_FAINT);
      }
      if (r == A.row && s == A.step) {
        cv.drawRect(x - 1, y - 1, 13, 11, TFT_WHITE);
        cv.drawRect(x - 2, y - 2, 15, 13, TFT_WHITE);
      }
    }
  }
  cv.drawFastHLine(0, 93, SCREEN_W, C_LINE);
  if (A.tour) {
    drawCoach();
  } else {
    String line;
    uint16_t c1;
    if (A.msg.length() && (int32_t)(millis() - A.msgUntil) < 0) {
      line = A.msg;
      c1 = A.msgColor;
    } else {
      line = rowStateLine();
      c1 = cellOn(pat(), A.row, A.step) ? ROWS[A.row].col : TFT_WHITE;
    }
    txt(2, 96, clip(line, 39), c1);
    int x = keyHint(2, 106, "Space", "play/stop");
    x = keyHint(x, 106, "Enter", "on/off");
    keyHint(x, 106, "Esc", "exit");
    x = keyHint(2, 115, "; . , /", "move");
    x = keyHint(x, 115, "-/=", "speed");
    x = keyHint(x, 115, "9/0", "vol");
    keyHint(x, 115, "M", "mute");
  }
  cv.fillRect(0, 124, SCREEN_W, 11, 0x0841);
  int x = keyHint(2, 126, "N", "New");
  x = keyHint(x, 126, "O", "Open");
  x = keyHint(x, 126, "S", "Save");
  x = keyHint(x, 126, "H", "Help");
  keyHint(x, 126, "Tab", "Sound");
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
  cv.drawRect(x, y, w, h, 0x6B4D);
  cv.fillRect(x + 1, y + 1, (int)((w - 2) * v), h - 2, col);
}

void drawSound() {
  cv.fillSprite(TFT_BLACK);
  drawHeader();
  const int r = A.row;
  const uint16_t col = ROWS[r].col;
  txt(4, 15, String("TUNE THE SOUND: ") + ROWS[r].name, col);
  if (!isDrumRow(r)) {
    const int t = r - NUM_DRUMS;
    const SynthParams &p = eng.song.synth[t];
    float vals[NUM_SET] = {0, p.cutoff, p.reso, p.envAmt, (p.ampDecRate - DEC_MIN) / (DEC_MAX - DEC_MIN), p.volume, 0};
    int y = 27;
    for (int i = 0; i < NUM_SET; i++) {
      const bool sel = i == A.soundSel;
      if (sel) cv.fillRect(0, y - 1, 142, 10, 0x0210);
      txt(7, y, SET_NAME[i], sel ? TFT_WHITE : C_DIM);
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
    txt(2, 98, clip(about, 39), TFT_WHITE);
    // live shape and levels on the right
    const int sx = 150, sy = 15, sw = 86, sh = 44;
    cv.drawRect(sx, sy, sw, sh, 0x6B4D);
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
    txt(4, 29, "Drums have one built-in sound each,", TFT_WHITE);
    txt(4, 39, "so there is nothing to tune here.", TFT_WHITE);
    txt(4, 55, String("All drums: ") + (eng.song.drumMute ? "MUTED" : "playing"), eng.song.drumMute ? C_WARN : C_OK);
    txt(4, 65, "(Left / Right turns them on or off)", C_DIM);
    txt(4, 81, "To tune a sound, go back (Tab) and", C_DIM);
    txt(4, 90, "pick Bass, Lead or Bell with ; .", C_DIM);
  }
  txt(2, 108, A.row >= NUM_DRUMS ? "; . pick a setting    , / change it" : "Enter = hear this drum", C_DIM);
  int x = keyHint(2, 117, "Enter", "hear it");
  x = keyHint(x, 117, "Space", "play/stop");
  keyHint(x, 117, "-/=", "speed");
  cv.fillRect(0, 124, SCREEN_W, 11, 0x0841);
  keyHint(2, 126, "Tab", "back to beat");
  keyHint(120, 126, "Esc", "back");
  ui::flush();
}

// ---- controls guide ---------------------------------------------------------------------------------------------------------------------
void drawHelp() {
  cv.fillSprite(TFT_BLACK);
  drawHeader();
  static const char *const K1[8] = {"Space", "; . , /", "Enter", "- =", "9 0", "[ ]", "Tab", "Bksp"};
  static const char *const D1[8] = {"play / stop", "move around the grid", "step on / off", "slower / faster (BPM)", "volume down / up, M mute", "change a Bass/Lead/Bell note", "tune the sound (advanced)", "clear this sound's row"};
  static const char *const K2[8] = {"N", "O", "S", "P", "A  G", "Esc", "Opt / G0", "Enter"};
  static const char *const D2[8] = {"New: pick a starter beat", "Open a saved beat", "Save, with a name (8 slots)", "Part A B C D (4 loops)", "accent / glide a melody note", "leave; asks if unsaved", "leave; keeps a draft", "replay the walkthrough"};
  const bool p2 = A.helpPage == 1;
  txt(3, 15, p2 ? "SAVING AND MORE   (2/2)" : "THE KEYS   (1/2)", C_INFO);
  txt(168, 15, ", / flip", C_DIM);
  int y = 27;
  for (int i = 0; i < 8; i++) {
    txt(3, y, p2 ? K2[i] : K1[i], C_KEY);
    txt(66, y, p2 ? D2[i] : D1[i], TFT_WHITE);
    y += 11;
  }
  cv.fillRect(0, 124, SCREEN_W, 11, 0x0841);
  keyHint(2, 126, "Esc", "back to beat");
  keyHint(120, 126, ", /", "flip page");
  ui::flush();
}

void drawScreen() {
  int on = 0;
  for (int r = 0; r < NUM_ROWS; r++)
    for (int s = 0; s < NUM_STEPS; s++) on += cellOn(pat(), r, s);
  String nm = eng.song.name;
  nm.replace(",", ";");
  nm.replace("=", ":");
  static const char *const VN[3] = {"beat", "sound", "help"};
  ui::setDetail(String("view=") + VN[A.view] + ",row=" + ROWS[A.row].name + ",step=" + (A.step + 1) + ",on=" + on + ",play=" + (int)eng.playing + ",head=" + (int)eng.lastStep.load() + ",bpm=" + (int)eng.song.bpm +
                ",vol=" + (int)volLevel + ",mute=" + (int)muted + ",dirty=" + (int)A.dirty + ",slot=" + A.slot + ",draft=" + (int)A.draft + ",tour=" + (int)A.tour + ",store=" + (int)A.storageOk +
                ",part=" + (char)('A' + eng.curPattern.load() % NUM_PATTERNS) + ",set=" + (int)A.soundSel + ",name=" + nm);
  switch (A.view) {
    case V_BEAT: drawBeat(); break;
    case V_SOUND: drawSound(); break;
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

// Returns the chosen slot, or -1 if cancelled. `saving` changes the wording and starts on the slot in use (or the first empty one).
int slotPicker(bool saving) {
  scanSlots();
  int sel = 0;
  if (saving) {
    sel = A.slot >= 0 ? A.slot : 0;
    if (A.slot < 0)
      for (int i = 0; i < NUM_SLOTS; i++)
        if (!A.info[i].exists) { sel = i; break; }
  } else if (A.slot >= 0) {
    sel = A.slot;
  }
  while (true) {
    ui::setScreen("tracker");
    ui::setDetail(String("view=") + (saving ? "save" : "open") + ",sel=" + (sel + 1));
    cv.fillScreen(ui::BG);
    ui::header(saving ? "SAVE YOUR BEAT" : "OPEN A BEAT");
    for (int i = 0; i < NUM_SLOTS; i++) {
      const int y = 17 + i * 11;
      const bool s = i == sel;
      if (s) {
        cv.fillRoundRect(3, y - 1, 234, 11, 2, ui::ACC_BG);
        cv.fillRect(3, y + 1, 2, 7, ui::ACC);
      }
      ui::text(10, y + 1, String(i + 1), s ? ui::ACC : ui::DIM);
      const bool ex = A.info[i].exists;
      ui::text(24, y + 1, clip(slotLabel(i), 24), !ex ? ui::DIM : (A.info[i].res == LoadResult::Ok ? ui::FG : ui::BAD));
      if (i == A.slot) ui::text(170, y + 1, "<- open now", ui::DIM);
    }
    ui::text(4, 106, "Saved on this deck's internal storage", ui::DIM);
    ui::text(4, 115, saving ? "Pick a slot, then you name the beat." : "Pick a beat to open.", ui::DIM);
    ui::footer(saving ? "; . pick  Ent save here  Esc cancel" : "; . pick  Ent open  Bksp del  Esc back");
    ui::flush();
    ui::Key k;
    while (!ui::pollNav(k)) delay(8);
    if (k.t == ui::Key::Up) sel = sel > 0 ? sel - 1 : NUM_SLOTS - 1;
    else if (k.t == ui::Key::Down) sel = sel < NUM_SLOTS - 1 ? sel + 1 : 0;
    else if (k.t == ui::Key::Enter) return sel;
    else if (k.t == ui::Key::Esc || k.t == ui::Key::Home) return -1;
    else if (k.t == ui::Key::Back && !saving && A.info[sel].exists) {
      const String dt = String("Delete slot ") + (sel + 1);
      if (ui::confirm(dt.c_str(), String("Delete \"") + slotLabel(sel) + "\" for good? This cannot be undone.")) {
        char p[32], t[32];
        slotPath(sel, p, sizeof p);
        slotTmpPath(sel, t, sizeof t);
        LittleFS.remove(p);
        if (LittleFS.exists(t)) LittleFS.remove(t);
        if (A.slot == sel) A.slot = -1;
        scanSlots();
      }
    }
  }
}

bool storageGuard(const char *what) {
  if (A.storageOk) return true;
  ui::message("Storage not available", String("The deck's internal storage is not ready, so you cannot ") + what +
                                           ". Beats still play and edit fine; they just will not be kept. Settings > Storage can reset it.",
              ui::WARN);
  return false;
}

// Save into a slot the user picks. Returns true only if the beat was written and verified.
bool doSaveFlow() {
  if (!storageGuard("save beats")) return false;
  const int slot = slotPicker(true);
  if (slot < 0) return false;
  const SlotInfo &si = A.info[slot];
  if (si.exists) {
    const String ow = String("Overwrite slot ") + (slot + 1);
    if (!ui::confirm(ow.c_str(), String("Slot ") + (slot + 1) + " already holds " + (si.res == LoadResult::Ok ? String("\"") + si.name + "\"" : String("a damaged file")) + ". Replace it with this beat?")) return false;
  }
  String name = eng.song.name[0] ? String(eng.song.name) : String("My beat");
  if (!ui::textInput("NAME YOUR BEAT", "Up to 12 letters or numbers:", name, NAME_LEN)) return false;
  sanitizeName(name.c_str(), eng.song.name);
  String err;
  if (!saveSlotFile(slot, err)) {
    ui::message("Could not save", String("The beat was not saved because ") + err + ". Nothing is lost: it is still here and you can try again, maybe in another slot.", ui::BAD);
    return false;
  }
  A.slot = slot;
  A.dirty = false;
  A.draft = false;
  removeDraft();
  ui::beep(ui::Beep::Ok);
  say(String("Saved \"") + eng.song.name + "\" to slot " + (slot + 1), C_OK);
  return true;
}

// Before something replaces the current beat: true = go ahead.
bool guardUnsaved(const char *why) {
  if (!A.dirty) return true;
  static const char *const O[3] = {"Save it first", "Do not save", "Cancel"};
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

void doOpen() {
  if (!storageGuard("open saved beats")) return;
  const int slot = slotPicker(false);
  if (slot < 0) return;
  static Song t;
  LoadResult why = LoadResult::Ok;
  Rd r = readSlot(slot, t, why);
  if (r == Rd::Missing) {
    say(String("Slot ") + (slot + 1) + " is empty. Nothing to open.", C_WARN);
    return;
  }
  if (r == Rd::IoError) {
    ui::message("Could not open", String("Slot ") + (slot + 1) + " could not be read from storage. Your current beat is unchanged.", ui::BAD);
    return;
  }
  if (r == Rd::Invalid) {
    ui::message("Could not open", String("Slot ") + (slot + 1) + " is damaged (" + loadResultText(why) + "), so it was not opened. Your current beat is unchanged. You can delete it in the Open list with Backspace.", ui::BAD);
    return;
  }
  if (!guardUnsaved("opening another")) return;
  eng.playing = false;
  eng.song = t;
  eng.curPattern = 0;
  A.slot = slot;
  A.step = 0;
  A.dirty = false;
  A.draft = false;
  removeDraft();
  say(String("Opened \"") + t.name + "\" from slot " + (slot + 1), C_OK);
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

void toggleStep() {
  const int r = A.row, s = A.step;
  const uint8_t cp = eng.curPattern.load() % NUM_PATTERNS;
  const bool wasOn = cellOn(pat(), r, s);
  if (isDrumRow(r)) {
    toggleDrum(eng.song, cp, s, r);
    if (!wasOn) previewRow(r);
    say(String(ROWS[r].name) + (wasOn ? " removed from step " : " added to step ") + (s + 1), wasOn ? C_DIM : ROWS[r].col);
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
      say(String(ROWS[r].name) + " " + nb + " added to step " + (s + 1), ROWS[r].col);
    }
  }
  touch();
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
  say(String(ROWS[A.row].name) + " step " + (A.step + 1) + " is now " + nb, ROWS[A.row].col);
  touch();
}

void setSpeed(int delta) {
  int b = (int)eng.song.bpm + delta;
  b = constrain(b, BPM_MIN, BPM_MAX);
  eng.song.bpm = (uint16_t)b;
  say(String("Speed ") + b + " BPM" + (delta > 0 ? " (faster)" : " (slower)"), C_KEY);
  touch();
  tourEvent(EV_SPEED);
}

void setVolume(int delta) {
  volLevel = (uint8_t)constrain((int)volLevel + delta, 0, 10);
  if (volLevel > 0) muted = false;
  applyVolume();
  say(String("Volume ") + (int)volLevel + " of 10", C_KEY);
  A.redraw = true;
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
    say(ROWS[A.row].what, ROWS[A.row].col);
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
    if (!isHome && A.view != V_BEAT) {
      A.view = V_BEAT;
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
  if (k.t == K::Tab) {
    A.view = A.view == V_BEAT ? V_SOUND : V_BEAT;
    A.redraw = true;
    return false;
  }
  if (c == 'h') {
    A.view = A.view == V_HELP ? V_BEAT : V_HELP;
    A.helpPage = 0;
    A.redraw = true;
    return false;
  }

  if (A.view == V_HELP) {
    if (dStep) A.helpPage = (uint8_t)(1 - A.helpPage);
    else if (k.t == K::Enter) {
      A.tour = 1;
      A.view = V_BEAT;
    }
    A.redraw = true;
    return false;
  }

  if (A.view == V_SOUND) {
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

  // ---- Beat screen ----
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
      say(String("Part ") + (char)('A' + np) + " of 4. Each part is its own loop.", 0xFBE0);
      break;
    }
    case 'n': doNew(); A.redraw = true; break;
    case 'o': doOpen(); A.redraw = true; break;
    case 's': tourEvent(EV_SAVE); doSaveFlow(); A.redraw = true; break;
    default: break;
  }
  return false;
}

// "New here?" The first time ever (and never again once answered). Returns after setting A.tour if wanted.
void offerTour() {
  drawBeat();
  cv.fillRect(14, 24, 212, 64, 0x0210);
  cv.drawRect(14, 24, 212, 64, C_INFO);
  txt(24, 30, "MAKE A BEAT", C_INFO);
  txt(24, 43, "A starter beat is loaded.", TFT_WHITE);
  txt(24, 53, "Want a quick walkthrough?", TFT_WHITE);
  txt(24, 63, "(5 steps, about 30 seconds)", C_DIM);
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
    if (A.view == V_BEAT && eng.playing && ls != shownStep) A.redraw = true;
    shownStep = ls;
    if (A.view == V_SOUND && eng.playing && millis() - lastScope > 60) {  // ~16 fps scope
      lastScope = millis();
      A.redraw = true;
    }
    if (A.msg.length() && (int32_t)(millis() - A.msgUntil) >= 0) {
      A.msg = "";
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
