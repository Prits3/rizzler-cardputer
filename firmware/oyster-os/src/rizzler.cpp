#include "rizzler.h"

#include "prefs.h"
#include "rizzler_frames.h"
#include "ui.h"

static_assert(RZ_BG565 == ui::BG, "sprite background must equal the UI background (no transparency mask is used)");

namespace rizzler {

static dk::ClipTiming clips[4];
static dk::Pet *pet = nullptr;
static dk::Dialogue *dlg = nullptr;
static String speech_;
static uint32_t speechUntil_ = 0, speechVer_ = 0, lastChatter_ = 0, lastSpeech_ = 0;
static bool speaking_ = false;
static uint16_t win[PET_W * PET_H];  // decoded window, rebuilt only when the frame or bob changes
static uint16_t pal[16];            // palette in the byte order pushImage(uint16_t*) expects (big-endian RGB565)

void begin() {
  for (int i = 0; i < 16; i++) pal[i] = __builtin_bswap16(RZ_PALETTE[i]);
  for (int i = 0; i < 4; i++) {
    clips[i].first = RZ_CLIPS[i].first;
    clips[i].count = RZ_CLIPS[i].count;
    for (int k = 0; k < 4; k++) clips[i].ms[k] = RZ_CLIPS[i].ms[k];
  }
  uint32_t seed = esp_random();
  pet = new dk::Pet(clips, seed);
  dlg = new dk::Dialogue(esp_random());
  pet->setSleepAfter(60000);
  pet->event(dk::PetEvent::Boot, millis());
  lastChatter_ = millis();
}

static void setSpeech(const String &s, uint32_t ms) {
  speech_ = s;
  speechUntil_ = millis() + ms;
  speaking_ = true;
  speechVer_++;
  lastSpeech_ = millis();
}

bool say(dk::Say s, bool requested) {
  if (!requested && !dk::mayVolunteer(s, (dk::Talk)P.talk)) return false;
  setSpeech(dlg->pick(s), s == dk::Say::FocusDone ? 15000 : 7000);
  return true;
}

void sayText(const String &s, uint32_t ms) { setSpeech(s, ms); }

const String &speech() {
  if (speaking_ && (int32_t)(millis() - speechUntil_) >= 0) {  // expired: callers see the change through speechVersion()
    speaking_ = false;
    speech_ = "";
    speechVer_++;
  }
  return speech_;
}
bool speaking() { speech(); return speaking_; }
uint32_t speechVersion() { speech(); return speechVer_; }

void touch() {
  pet->touch(millis());
  if (pet->consumeWoke()) say(dk::Say::WakeUp);
}

bool tick() { return pet->tick(millis()); }
dk::Mood mood() { return pet->mood(); }
int frame() { return pet->frame(); }

void event(dk::PetEvent e) { pet->event(e, millis()); }
void acknowledge() { pet->acknowledge(millis()); }

static inline const uint8_t *frameData(int f) { return RZ_FRAMES_64[f]; }

static void decode(int f, int bob) {
  const uint8_t *src = frameData(f);
  for (int i = 0; i < PET_W * PET_H; i++) win[i] = pal[0];
  int top = 2 + bob;  // sprite row 0 lands on window row `top`
  for (int y = 0; y < 64; y++) {
    uint16_t *row = &win[(top + y) * PET_W];
    const uint8_t *s = &src[y * 32];
    for (int x = 0; x < 32; x++) {
      uint8_t b = pgm_read_byte(&s[x]);
      row[2 * x] = pal[b >> 4];
      row[2 * x + 1] = pal[b & 15];
    }
  }
}

void draw(LovyanGFX &g, int x, int y) {
  decode(pet->frame(), pet->bobY());
  g.pushImage(x, y, PET_W, PET_H, win);
}

void blit(int x, int y) {
  decode(pet->frame(), pet->bobY());
  ui::cv.pushImage(x, y, PET_W, PET_H, win);          // keeps the canvas (and developer-console screenshots) in step
  M5Cardputer.Display.pushImage(x, y, PET_W, PET_H, win);  // only this rectangle goes over SPI
}

void drawSmall(LovyanGFX &g, int x, int y, int f) {
  static uint16_t sm[32 * 32];
  const uint8_t *src = RZ_FRAMES_32[constrain(f, 0, 15)];
  for (int i = 0; i < 32 * 16; i++) {
    uint8_t b = pgm_read_byte(&src[i]);
    sm[2 * i] = pal[b >> 4];
    sm[2 * i + 1] = pal[b & 15];
  }
  g.pushImage(x, y, 32, 32, sm);
}

void maybeChatter() {
  uint32_t now = millis();
  if (P.talk != (uint8_t)dk::Talk::Chatty) return;
  if (now - lastChatter_ < 150000) return;                 // rare
  if (now - pet->lastInput() < 10000) return;              // never while the user is actively doing something
  if (pet->mood() == dk::Mood::Sleepy || speaking_) return;
  lastChatter_ = now;
  say(dk::Say::Chatter);
}

void announceFocusDone(uint32_t newMilestones) {
  event(dk::PetEvent::FocusDone);
  say(dk::Say::FocusDone, true);
  String t = speech_;
  for (int i = 0; newMilestones && i < dk::MS_COUNT; i++)
    if ((newMilestones >> i) & 1u) {
      t += String("\nMilestone: ") + dk::milestoneName(i);
      break;
    }
  ui::toast(t, 8, 9000);
}

void announceMilestones(uint32_t mask) {
  if (!mask) return;
  for (int i = 0; i < dk::MS_COUNT; i++)
    if ((mask >> i) & 1u) {
      ui::toast(String("Milestone: ") + dk::milestoneName(i), 9, 6000);
      return;  // one toast at a time; the full list is in the Rizzler panel
    }
}

}  // namespace rizzler
