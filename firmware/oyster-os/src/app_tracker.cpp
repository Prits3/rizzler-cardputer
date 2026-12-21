// Tracker screen for Oyster OS: a port of Cardputer-Adv-Tracker (MIT, commit 5c7e4f7a) with real save/load.
// DSP, sequencer, song model and the save-file format live in tracker_logic.* (unit-tested on the host).
// This file is the hardware-facing part: keyboard, drawing on the shared ui::cv canvas, audio task, LittleFS.
// NOTHING IN THIS FILE HAS BEEN RUN ON A DEVICE (see BUILD.md "Tracker").
#include <LittleFS.h>
#include <M5Cardputer.h>

#include <cstring>

#include "app.h"
#include "tracker_logic.h"

using namespace trk;
using ui::cv;

namespace {

constexpr int AUDIO_BUF_LEN = 256;
constexpr int SCREEN_W = ui::W;
constexpr const char *DIR = "/trk";

enum Page : uint8_t { PAGE_PATTERN, PAGE_SOUND, PAGE_FILE, PAGE_HELP, PAGE_COUNT };
const char *const PAGE_TAG[PAGE_COUNT] = {"[PAT]", "[SND]", "[FILE]", "[HELP]"};

const uint16_t SYNTH_COL[NUM_SYNTHS] = {0x07FF, 0x07E0, 0xFFE0};
const uint16_t DRUM_COL = 0xF81F;
uint16_t trackColor(int t) { return t < NUM_SYNTHS ? SYNTH_COL[t] : DRUM_COL; }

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
  sp.setVolume(200);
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

// ---- app state -----------------------------------------------------------------------------------------------------------
struct SlotInfo {
  bool exists = false;
  LoadResult res = LoadResult::Ok;
  char name[NAME_LEN + 1] = {0};
};
struct App {
  uint8_t track = 0, step = 0, octave = 4, lane = 0;
  Page page = PAGE_PATTERN;
  bool dirty = false;
  int slot = -1;  // slot last loaded/saved (-1 = none)
  int sel = 0;    // FILE page cursor
  bool redraw = true;
  String status;
  uint16_t statusColor = ui::DIM;
  SlotInfo info[NUM_SLOTS];
} A;

Pattern &pat() { return eng.song.patterns[eng.curPattern.load() % NUM_PATTERNS]; }
void touch() {
  A.dirty = true;
  A.redraw = true;
}

// ---- files -----------------------------------------------------------------------------------------------------------------
// Result of reading one slot: IoError means the file could not be read at all (distinct from a file that is corrupt).
enum class Rd { Ok, Missing, IoError, Invalid };

Rd readSlot(int slot, Song &out, LoadResult &why) {
  char path[32];
  if (!slotPath(slot, path, sizeof path)) return Rd::IoError;
  if (!LittleFS.exists(path)) return Rd::Missing;
  File f = LittleFS.open(path, "r");
  if (!f) return Rd::IoError;
  size_t sz = f.size();
  if (sz > FILE_LEN + 64) {  // refuse oversized files without reading them
    f.close();
    why = LoadResult::TooLong;
    return Rd::Invalid;
  }
  uint8_t buf[FILE_LEN + 64];
  size_t n = f.read(buf, sz);
  f.close();
  if (n != sz) return Rd::IoError;
  why = deserialize(buf, n, out);
  return why == LoadResult::Ok ? Rd::Ok : Rd::Invalid;
}

// A save interrupted between "temp written" and "renamed" leaves slotN.tmp. Finish it if it is valid, else drop it.
void recoverTmp(int slot) {
  char tmp[32], fin[32];
  if (!slotTmpPath(slot, tmp, sizeof tmp) || !slotPath(slot, fin, sizeof fin) || !LittleFS.exists(tmp)) return;
  bool good = false;
  if (!LittleFS.exists(fin)) {
    File f = LittleFS.open(tmp, "r");
    if (f && f.size() == FILE_LEN) {
      uint8_t buf[FILE_LEN];
      Song t;
      good = f.read(buf, FILE_LEN) == FILE_LEN && deserialize(buf, FILE_LEN, t) == LoadResult::Ok;
    }
    if (f) f.close();
  }
  if (good && LittleFS.rename(tmp, fin)) return;
  LittleFS.remove(tmp);
}

void scanSlots() {
  if (!LittleFS.exists(DIR)) LittleFS.mkdir(DIR);
  for (int i = 0; i < NUM_SLOTS; i++) {
    recoverTmp(i);
    SlotInfo &s = A.info[i];
    s = SlotInfo();
    Song t;
    LoadResult why = LoadResult::Ok;
    Rd r = readSlot(i, t, why);
    s.exists = r != Rd::Missing;
    s.res = r == Rd::Ok ? LoadResult::Ok : (r == Rd::IoError ? LoadResult::TooShort : why);
    if (r == Rd::Ok) {
      std::strncpy(s.name, t.name, NAME_LEN);
    }
  }
}

// Atomic save: write slotN.tmp, read it back and compare, then rename over slotN.otk.
bool saveSlot(int slot, String &err) {
  char tmp[32], fin[32];
  if (!slotTmpPath(slot, tmp, sizeof tmp) || !slotPath(slot, fin, sizeof fin)) {
    err = "bad slot";
    return false;
  }
  if (!LittleFS.exists(DIR) && !LittleFS.mkdir(DIR)) {
    err = "cannot create /trk";
    return false;
  }
  uint8_t buf[FILE_LEN];
  size_t n = serialize(eng.song, buf, sizeof buf);
  if (n != FILE_LEN) {
    err = "serialize failed";
    return false;
  }
  if (LittleFS.totalBytes() - LittleFS.usedBytes() < FILE_LEN * 2 + 4096) {
    err = "not enough free space";
    return false;
  }
  File f = LittleFS.open(tmp, "w");
  if (!f) {
    err = "cannot open temp file";
    return false;
  }
  size_t w = f.write(buf, n);
  f.close();
  if (w != n) {
    LittleFS.remove(tmp);
    err = "write failed";
    return false;
  }
  {
    File v = LittleFS.open(tmp, "r");
    uint8_t chk[FILE_LEN];
    bool same = v && v.size() == n && v.read(chk, n) == n && std::memcmp(chk, buf, n) == 0;
    if (v) v.close();
    if (!same) {
      LittleFS.remove(tmp);
      err = "verify after write failed";
      return false;
    }
  }
  if (!LittleFS.rename(tmp, fin)) {  // some backends refuse to replace an existing file; retry after removing it
    LittleFS.remove(fin);
    if (!LittleFS.rename(tmp, fin)) {
      err = "rename failed (data kept as slot temp file)";
      return false;
    }
  }
  File c = LittleFS.open(fin, "r");
  bool ok = c && c.size() == n;
  if (c) c.close();
  if (!ok) {
    err = "final file check failed";
    return false;
  }
  return true;
}

// ---- drawing -----------------------------------------------------------------------------------------------------------------
void drawHeaderCommon(const char *tag) {
  cv.setTextSize(1);
  cv.setTextColor(TFT_WHITE);
  cv.setCursor(1, 2);
  cv.printf("BPM:%3d", eng.song.bpm);
  cv.setCursor(50, 2);
  if (eng.playing) {
    cv.setTextColor(0x07E0);
    cv.print(">>");
  } else {
    cv.setTextColor(0xF800);
    cv.print("||");
  }
  cv.setCursor(68, 2);
  cv.setTextColor(0xFBE0);
  cv.printf("P:%c", 'A' + eng.curPattern.load());
  cv.setCursor(92, 2);
  cv.setTextColor(TFT_WHITE);
  cv.printf("O:%d", A.octave);
  cv.setCursor(112, 2);
  cv.setTextColor(0x7BEF);
  cv.print(tag);
  cv.setCursor(148, 2);  // song slot + unsaved marker
  cv.setTextColor(A.dirty ? 0xFD20 : 0x7BEF);
  if (A.slot >= 0) cv.printf("S%d%c", A.slot + 1, A.dirty ? '*' : ' ');
  else cv.printf("S-%c", A.dirty ? '*' : ' ');
  for (int t = 0; t < NUM_SYNTHS; t++) {
    cv.setCursor(175 + t * 12, 2);
    cv.setTextColor(eng.song.synthMute[t] ? 0x3186 : SYNTH_COL[t]);
    cv.printf("%d", t + 1);
  }
  cv.setCursor(175 + NUM_SYNTHS * 12, 2);
  cv.setTextColor(eng.song.drumMute ? 0x3186 : DRUM_COL);
  cv.print("D");
  cv.drawFastHLine(0, 12, SCREEN_W, 0x2104);
}

void drawPattern() {
  cv.fillSprite(TFT_BLACK);
  const int totalTracks = NUM_SYNTHS + 1, colW = SCREEN_W / totalTracks, headerH = 13, trackHeaderH = 9, gridTop = headerH + trackHeaderH, rowH = 7;
  drawHeaderCommon(PAGE_TAG[PAGE_PATTERN]);
  for (int t = 0; t < totalTracks; t++) {
    int x = t * colW;
    cv.fillRect(x, headerH, colW - 1, trackHeaderH, trackColor(t));
    cv.setTextColor(TFT_BLACK);
    cv.setCursor(x + 2, headerH + 1);
    if (t < NUM_SYNTHS) cv.printf("%s%d", WAVE_NAMES[eng.song.synth[t].waveform % W_COUNT], t + 1);
    else cv.print("DRUM");
    if (t == A.track) cv.drawRect(x, headerH, colW - 1, trackHeaderH, TFT_WHITE);
  }
  const bool pl = eng.playing;
  const uint8_t ps = eng.lastStep.load();
  for (int s = 0; s < NUM_STEPS; s++) {
    int y = gridTop + s * rowH;
    bool isBeat = (s % 4 == 0), isPlay = pl && s == ps;
    for (int t = 0; t < totalTracks; t++) {
      int x = t * colW;
      uint16_t bg = TFT_BLACK;
      if (isBeat) bg = 0x0841;
      if (isPlay) bg = 0x1082;
      if (t == A.track && s == A.step) bg = 0x2945;
      cv.fillRect(x, y, colW - 1, rowH - 1, bg);
      if (t == 0) {
        cv.setTextColor(isBeat ? 0x6B4D : 0x3186);
        cv.setCursor(x + 1, y);
        cv.printf("%X", s);
      }
      if (t < NUM_SYNTHS) {
        const SynthCell &c = pat().synth[t][s];
        if (c.note != TN_EMPTY) {
          uint16_t nc = isPlay ? TFT_WHITE : SYNTH_COL[t];
          if (eng.song.synthMute[t]) nc = 0x3186;
          cv.setTextColor(nc);
          cv.setCursor(x + 8, y);
          cv.printf("%s%d", NOTE_NAMES[c.note % 13], c.octave);
          if (c.accent) {
            cv.setTextColor(0xFD20);
            cv.setCursor(x + colW - 12, y);
            cv.print("!");
          }
          if (c.slide) {
            cv.setTextColor(0x07FF);
            cv.setCursor(x + colW - 6, y);
            cv.print("~");
          }
        } else {
          cv.setTextColor(0x18C3);
          cv.setCursor(x + 8, y);
          cv.print("---");
        }
      } else {
        const DrumCell &d = pat().drums[s];
        int dx = x + 3;
        cv.setTextColor(d.kick ? 0xF800 : 0x18C3);  cv.setCursor(dx, y);      cv.print("K");
        cv.setTextColor(d.snare ? 0xFFE0 : 0x18C3); cv.setCursor(dx + 11, y); cv.print("S");
        cv.setTextColor(d.hihat ? 0x07E0 : 0x18C3); cv.setCursor(dx + 22, y); cv.print("H");
        cv.setTextColor(d.clap ? 0xF81F : 0x18C3);  cv.setCursor(dx + 33, y); cv.print("C");
        if (t == A.track && s == A.step) cv.drawRect(dx + A.lane * 11 - 1, y, 10, rowH - 1, TFT_WHITE);
      }
    }
  }
  ui::flush();
}

void drawBar(int x, int y, int w, int h, float v, uint16_t col) {
  if (v < 0) v = 0;
  if (v > 1) v = 1;
  cv.drawRect(x, y, w, h, 0x4208);
  cv.fillRect(x + 1, y + 1, (int)((w - 2) * v), h - 2, col);
}

void drawSound() {
  cv.fillSprite(TFT_BLACK);
  const int headerH = 13;
  drawHeaderCommon(PAGE_TAG[PAGE_SOUND]);
  if (A.track < NUM_SYNTHS) {
    const SynthParams &p = eng.song.synth[A.track];
    const SynthVoice &v = eng.synths[A.track];
    uint16_t col = SYNTH_COL[A.track];
    int y = headerH + 2, barW = 80, barH = 6, lx = 4, bx = 55;
    cv.setTextColor(col);
    cv.setCursor(lx, y);
    cv.printf("=== SYNTH %d ===", A.track + 1);
    y += 12;
    cv.setTextColor(TFT_WHITE);
    cv.setCursor(lx, y);
    cv.printf("Wave: %s", WAVE_NAMES[p.waveform % W_COUNT]);
    y += 10;
    const char *labels[4] = {"Cut:", "Res:", "Env:", "Dec:"};
    float vals[4] = {p.cutoff, p.reso, p.envAmt, (p.ampDecRate - DEC_MIN) / (DEC_MAX - DEC_MIN)};
    uint16_t cols[4] = {col, col, 0xFBE0, 0xFD20};
    for (int i = 0; i < 4; i++) {
      cv.setTextColor(TFT_WHITE);
      cv.setCursor(lx, y);
      cv.print(labels[i]);
      drawBar(bx, y, barW, barH, vals[i], cols[i]);
      y += 10;
    }
    cv.setTextColor(TFT_WHITE);
    cv.setCursor(lx, y);
    cv.print("Vol:");
    drawBar(bx, y, barW, barH, p.volume, 0x07E0);
    y += 10;
    cv.setCursor(lx, y);
    cv.printf("Active: %s  Slide: %s", v.active ? "Y" : "N", v.slideActive ? "Y" : "N");

    int sx = 145, sy = headerH + 5, sw = 90, sh = 50;
    cv.drawRect(sx, sy, sw, sh, 0x2104);
    int midY = sy + sh / 2;
    cv.drawFastHLine(sx, midY, sw, 0x1082);
    uint16_t head = eng.scopeHead.load(std::memory_order_acquire);
    for (int i = 1; i < sw; i++) {
      float a = eng.scope[(uint16_t)(head - sw + i - 1) % SCOPE_LEN], b = eng.scope[(uint16_t)(head - sw + i) % SCOPE_LEN];
      int y1 = midY - (int)(a * (sh / 2 - 2)), y2 = midY - (int)(b * (sh / 2 - 2));
      y1 = constrain(y1, sy + 1, sy + sh - 2);
      y2 = constrain(y2, sy + 1, sy + sh - 2);
      cv.drawLine(sx + i - 1, y1, sx + i, y2, col);
    }
    int vuY = sy + sh + 5;
    for (int s = 0; s < NUM_SYNTHS; s++) {
      int len = (int)(eng.synths[s].ampEnv * eng.song.synth[s].volume * 30);
      cv.fillRect(sx, vuY + s * 8, constrain(len, 0, 30), 5, SYNTH_COL[s]);
      cv.drawRect(sx, vuY + s * 8, 30, 5, 0x2104);
    }
    float dl = 0;
    for (int d = 0; d < NUM_DRUMS; d++) dl += eng.drums[d].ampEnv * 0.25f;
    cv.fillRect(sx, vuY + NUM_SYNTHS * 8, constrain((int)(dl * 30), 0, 30), 5, DRUM_COL);
    cv.drawRect(sx, vuY + NUM_SYNTHS * 8, 30, 5, 0x2104);
  } else {
    int y = headerH + 4;
    cv.setTextColor(DRUM_COL);
    cv.setCursor(4, y);
    cv.print("=== DRUMS ===");
    y += 14;
    const char *names[] = {"Kick", "Snare", "HiHat", "Clap"};
    const uint16_t cols[] = {0xF800, 0xFFE0, 0x07E0, 0xF81F};
    for (int d = 0; d < NUM_DRUMS; d++) {
      cv.setTextColor(cols[d]);
      cv.setCursor(10, y);
      cv.print(names[d]);
      int len = (int)(eng.drums[d].ampEnv * 60);
      cv.fillRect(60, y, constrain(len, 0, 60), 6, cols[d]);
      cv.drawRect(60, y, 60, 6, 0x2104);
      y += 12;
    }
  }
  ui::flush();
}

void drawFile() {
  cv.fillSprite(TFT_BLACK);
  drawHeaderCommon(PAGE_TAG[PAGE_FILE]);
  for (int i = 0; i < NUM_SLOTS; i++) {
    int y = 16 + i * 10;
    bool sel = i == A.sel;
    const SlotInfo &s = A.info[i];
    if (sel) cv.fillRect(0, y - 1, SCREEN_W, 10, 0x0210);
    uint16_t col = !s.exists ? 0x4208 : (s.res == LoadResult::Ok ? TFT_WHITE : 0xF800);
    cv.setTextColor(col, sel ? 0x0210 : TFT_BLACK);
    cv.setCursor(2, y);
    cv.print(sel ? ">" : " ");
    cv.setCursor(10, y);
    cv.printf("%d", i + 1);
    cv.setCursor(22, y);
    if (!s.exists) cv.print("(empty)");
    else if (s.res == LoadResult::Ok) cv.printf("%-12s", s.name[0] ? s.name : "(no name)");
    else cv.printf("CORRUPT: %s", loadResultText(s.res));
    if (i == A.slot) {
      cv.setCursor(SCREEN_W - 30, y);
      cv.print("LOAD");
    }
  }
  cv.setTextColor(A.statusColor, TFT_BLACK);
  cv.setCursor(2, 98);
  cv.print(A.status);
  cv.setTextColor(0x7BEF, TFT_BLACK);
  cv.setCursor(2, 110);
  cv.print("; . select  Enter=load  5=save here");
  cv.setCursor(2, 120);
  cv.print("Bksp=delete  Tab=next page  Esc=back");
  ui::flush();
}

void drawHelp() {
  cv.fillSprite(TFT_BLACK);
  int y = 2;
  cv.setTextSize(1);
  const struct { uint16_t c; const char *t; } L[] = {
      {0x07FF, "OYSTER TRACKER (Cardputer-Adv-Tracker port)"},
      {0xFFE0, "NOTES: Z X C V B N M = C..B"},
      {TFT_WHITE, "SHARP: H J K L / = C# D# F# G# A#"},
      {TFT_WHITE, "NAV:   W/S or ;/. =up/dn  A/D=left/right"},
      {TFT_WHITE, "       1-4=track [/]=octave Q/E=bpm"},
      {0x07E0, "PLAY:  SPACE=play/stop  P=demo"},
      {0xFBE0, "SOUND: F/G=cut R/T=res Y/U=env I/O=decay"},
      {0xFBE0, "       9=wave  0=mute  8=pattern  !=acc ~=slide"},
      {0xF81F, "DRUMS: ENTER=toggle  A/D=lane"},
      {0x07FF, "FILES: 5=slots (load/save/delete)  Tab=page"},
      {0x4A49, "Bksp=clear cell  Esc=back / leave"},
  };
  for (auto &l : L) {
    cv.setTextColor(l.c);
    cv.setCursor(2, y);
    cv.print(l.t);
    y += y == 2 ? 12 : 10;
  }
  ui::flush();
}

void drawScreen() {
  switch (A.page) {
    case PAGE_PATTERN: drawPattern(); break;
    case PAGE_SOUND: drawSound(); break;
    case PAGE_FILE: drawFile(); break;
    case PAGE_HELP: drawHelp(); break;
    default: break;
  }
}

// ---- file actions ----------------------------------------------------------------------------------------------------------------
void setStatus(const String &s, uint16_t c) {
  A.status = s;
  A.statusColor = c;
}

void doLoad(int slot) {
  Song t;
  LoadResult why = LoadResult::Ok;
  Rd r = readSlot(slot, t, why);
  if (r == Rd::Missing) {
    setStatus("Slot " + String(slot + 1) + " is empty", ui::WARN);
    return;
  }
  if (r == Rd::IoError) {
    ui::message("Load failed", "Could not read slot " + String(slot + 1) + ". Nothing was loaded; your current song is unchanged.", ui::BAD);
    return;
  }
  if (r == Rd::Invalid) {
    ui::message("Load rejected", "Slot " + String(slot + 1) + " is not a valid song: " + loadResultText(why) +
                                     ". Nothing was loaded; your current song is unchanged.", ui::BAD);
    return;
  }
  if (A.dirty && !ui::confirm("Load song", "Replace the current song? Unsaved changes will be lost.")) return;
  eng.playing = false;  // stop the sequencer before swapping the song
  eng.song = t;
  eng.curPattern = 0;
  A.slot = slot;
  A.dirty = false;
  A.step = 0;
  setStatus("Loaded slot " + String(slot + 1) + ": " + t.name, ui::OK);
}

void doSave(int slot) {
  const SlotInfo &si = A.info[slot];
  const String ow = "Overwrite slot " + String(slot + 1);
  if (si.exists &&
      !ui::confirm(ow.c_str(), "Slot " + String(slot + 1) + " already holds " +
                       (si.res == LoadResult::Ok ? String("\"") + si.name + "\"" : String("a damaged file")) + ". Overwrite it?"))
    return;
  String name = eng.song.name[0] ? String(eng.song.name) : String();
  if (!name.length()) {
    char d[NAME_LEN + 1];
    defaultName(slot, d);
    name = d;
  }
  const String st = "Save to slot " + String(slot + 1);
  if (!ui::textInput(st.c_str(), "Song name (max 12 chars):", name, NAME_LEN)) {
    setStatus("Save cancelled", ui::DIM);
    return;
  }
  sanitizeName(name.c_str(), eng.song.name);
  String err;
  if (!saveSlot(slot, err)) {
    ui::message("Save failed", "Could not save to slot " + String(slot + 1) + ": " + err + ". Your song is still in memory.", ui::BAD);
    return;
  }
  A.slot = slot;
  A.dirty = false;
  setStatus("Saved slot " + String(slot + 1) + ": " + eng.song.name + " (" + String((unsigned)FILE_LEN) + " B)", ui::OK);
}

void doDelete(int slot) {
  if (!A.info[slot].exists) {
    setStatus("Slot " + String(slot + 1) + " is already empty", ui::DIM);
    return;
  }
  const String dt = "Delete slot " + String(slot + 1);
  if (!ui::confirm(dt.c_str(), "Delete slot " + String(slot + 1) + " permanently? This cannot be undone.")) return;
  char p[32], t[32];
  slotPath(slot, p, sizeof p);
  slotTmpPath(slot, t, sizeof t);
  bool ok = LittleFS.remove(p);
  if (LittleFS.exists(t)) LittleFS.remove(t);
  if (A.slot == slot) A.slot = -1;
  setStatus(ok ? "Deleted slot " + String(slot + 1) : "Delete failed for slot " + String(slot + 1), ok ? ui::OK : ui::BAD);
}

void openFilePage() {
  A.page = PAGE_FILE;
  scanSlots();
  A.redraw = true;
}

// ---- input -----------------------------------------------------------------------------------------------------------------------
void enterNote(uint8_t note) {
  uint8_t cp = eng.curPattern.load();
  if (A.track >= NUM_SYNTHS) {
    toggleDrum(eng.song, cp, A.step, A.lane);
  } else {
    setNote(eng.song, cp, A.track, A.step, note, A.octave);
    eng.requestPreview(A.track, note, A.octave);
  }
  if (A.step < NUM_STEPS - 1) A.step++;
  touch();
}

float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }

// returns true when the tracker should exit
bool handleKey(const ui::Key &k) {
  using K = ui::Key;
  const bool isHome = k.t == K::Home;
  if (isHome) ui::clearHome();  // the tracker has its own confirm dialogs, which must stay usable; re-issued below once we leave
  const uint8_t cp = eng.curPattern.load();
  char c = k.t == K::Char ? k.c : 0;
  if (k.t == K::Up) c = (A.page == PAGE_FILE) ? ';' : 'w';
  if (k.t == K::Down) c = (A.page == PAGE_FILE) ? '.' : 's';
  if (k.t == K::Left) c = 'a';
  if (k.t == K::Right) c = 'd';

  if (k.t == K::Esc || isHome) {
    if (A.page != PAGE_PATTERN && !isHome) {
      A.page = PAGE_PATTERN;
      A.redraw = true;
      return false;
    }
    if (A.dirty && !ui::confirm("Leave tracker", "Unsaved changes will be lost. Leave the tracker?")) {
      A.redraw = true;
      return false;
    }
    if (isHome) ui::injectKey(k);  // carry on to the home screen after leaving
    return true;
  }
  if (k.t == K::Tab) {
    A.page = (Page)((A.page + 1) % PAGE_COUNT);
    if (A.page == PAGE_FILE) scanSlots();
    A.redraw = true;
    return false;
  }

  if (A.page == PAGE_FILE) {
    if (c == ';' || c == 'w') { if (A.sel > 0) A.sel--; }
    else if (c == '.' || c == 's') { if (A.sel < NUM_SLOTS - 1) A.sel++; }
    else if (k.t == K::Enter) { doLoad(A.sel); scanSlots(); }
    else if (c == '5') { doSave(A.sel); scanSlots(); }
    else if (k.t == K::Back) { doDelete(A.sel); scanSlots(); }
    else return false;
    A.redraw = true;
    return false;
  }
  if (A.page == PAGE_HELP) return false;

  if (k.t == K::Back) {  // clear the current cell
    if (A.track < NUM_SYNTHS) clearCell(eng.song, cp, A.track, A.step, A.octave);
    else clearCell(eng.song, cp, NUM_SYNTHS, A.step, A.octave);
    touch();
    return false;
  }
  if (k.t == K::Enter) {
    if (A.track >= NUM_SYNTHS) {
      toggleDrum(eng.song, cp, A.step, A.lane);
      if (A.step < NUM_STEPS - 1) A.step++;
      touch();
    }
    return false;
  }
  if (!c) return false;

  if (A.track < NUM_SYNTHS) {  // synth parameter edits (work on any edit page, as upstream)
    SynthParams &p = eng.song.synth[A.track];
    switch (c) {
      case 'f': p.cutoff = clamp01(p.cutoff + 0.05f); touch(); return false;
      case 'g': p.cutoff = clamp01(p.cutoff - 0.05f); touch(); return false;
      case 'r': p.reso = clamp01(p.reso + 0.05f); touch(); return false;
      case 't': p.reso = clamp01(p.reso - 0.05f); touch(); return false;
      case 'y': p.envAmt = clamp01(p.envAmt + 0.05f); touch(); return false;
      case 'u': p.envAmt = clamp01(p.envAmt - 0.05f); touch(); return false;
      case 'i': p.ampDecRate = min(DEC_MAX, p.ampDecRate + 0.00005f); touch(); return false;
      case 'o': p.ampDecRate = max(DEC_MIN, p.ampDecRate - 0.00005f); touch(); return false;
      case '9': p.waveform = (uint8_t)((p.waveform + 1) % W_COUNT); touch(); return false;
      default: break;
    }
  }
  switch (c) {
    case 'w': case ';': if (A.step > 0) A.step--; A.redraw = true; break;
    case 's': case '.': if (A.step < NUM_STEPS - 1) A.step++; A.redraw = true; break;
    case 'a':
      if (A.track >= NUM_SYNTHS && A.lane > 0) A.lane--;
      else if (A.track > 0) { A.track--; if (A.track >= NUM_SYNTHS) A.lane = 3; }
      A.redraw = true;
      break;
    case 'd':
      if (A.track >= NUM_SYNTHS && A.lane < 3) A.lane++;
      else if (A.track < NUM_SYNTHS) { A.track++; if (A.track >= NUM_SYNTHS) A.lane = 0; }
      A.redraw = true;
      break;
    case '1': A.track = 0; A.redraw = true; break;
    case '2': A.track = 1; A.redraw = true; break;
    case '3': A.track = 2; A.redraw = true; break;
    case '4': A.track = NUM_SYNTHS; A.lane = 0; A.redraw = true; break;
    case ']': if (A.octave < OCT_MAX) A.octave++; A.redraw = true; break;
    case '[': if (A.octave > OCT_MIN) A.octave--; A.redraw = true; break;
    case 'q': if (eng.song.bpm > BPM_MIN) { eng.song.bpm -= 5; if (eng.song.bpm < BPM_MIN) eng.song.bpm = BPM_MIN; } touch(); break;
    case 'e': if (eng.song.bpm < BPM_MAX) { eng.song.bpm += 5; if (eng.song.bpm > BPM_MAX) eng.song.bpm = BPM_MAX; } touch(); break;
    case ' ': eng.playing = !eng.playing; A.redraw = true; break;
    case '8': eng.curPattern = (uint8_t)((cp + 1) % NUM_PATTERNS); A.redraw = true; break;
    case '0':
      if (A.track < NUM_SYNTHS) eng.song.synthMute[A.track] = !eng.song.synthMute[A.track];
      else eng.song.drumMute = !eng.song.drumMute;
      touch();
      break;
    case '!':
      if (A.track < NUM_SYNTHS) { auto &x = pat().synth[A.track][A.step]; x.accent = !x.accent; touch(); }
      break;
    case '~':
      if (A.track < NUM_SYNTHS) { auto &x = pat().synth[A.track][A.step]; x.slide = !x.slide; touch(); }
      break;
    case 'z': enterNote(TN_C); break;
    case 'x': enterNote(TN_D); break;
    case 'c': enterNote(TN_E); break;
    case 'v': enterNote(TN_F); break;
    case 'b': enterNote(TN_G); break;
    case 'n': enterNote(TN_A); break;
    case 'm': enterNote(TN_B); break;
    case 'h': enterNote(TN_CS); break;
    case 'j': enterNote(TN_DS); break;
    case 'k': enterNote(TN_FS); break;
    case 'l': enterNote(TN_GS); break;
    case '/': enterNote(TN_AS); break;
    case 'p':
      if (!eng.playing) { loadDemo(eng.song, cp); touch(); }
      break;
    case '5': openFilePage(); break;  // new: song slots (upstream key 5 was unused)
    default: break;
  }
  return false;
}

}  // namespace

void runTracker() {
  eng.init();
  A = App();
  A.status = "Songs are stored in " + String(DIR) + " (8 slots)";
  if (!LittleFS.exists(DIR)) LittleFS.mkdir(DIR);

  if (!startAudio()) {
    stopAudio();
    ui::message("Tracker", "Could not start the audio output (speaker or audio task failed to start). Nothing was changed.", ui::BAD);
    return;
  }

  uint8_t shownStep = 0xFF;
  uint32_t lastScope = 0;
  bool exitReq = false;
  while (!exitReq) {
    ui::Key k;
    while (!exitReq && ui::pollKey(k)) exitReq = handleKey(k);
    if (exitReq) break;

    uint8_t ls = eng.lastStep.load();
    if (A.page == PAGE_PATTERN && eng.playing && ls != shownStep) A.redraw = true;
    shownStep = ls;
    if (A.page == PAGE_SOUND && eng.playing && millis() - lastScope > 60) {  // ~16 fps scope
      lastScope = millis();
      A.redraw = true;
    }
    if (A.redraw) {
      A.redraw = false;
      drawScreen();
    }
    delay(8);
  }
  stopAudio();
}
