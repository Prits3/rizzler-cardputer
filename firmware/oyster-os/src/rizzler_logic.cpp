#include "rizzler_logic.h"

#include <cstdlib>
#include <cstring>
#include <vector>

namespace dk {

// ---- Pet -------------------------------------------------------------------------------------------------------------

uint32_t Pet::rand() {
  rng_ ^= rng_ << 13;
  rng_ ^= rng_ >> 17;
  rng_ ^= rng_ << 5;
  return rng_;
}

uint16_t Pet::stepDuration() const {
  uint32_t d = clips_[(int)mood_].ms[step_];
  if (mood_ == Mood::Idle && step_ == 0) d += extra_;
  return (uint16_t)(d > 65535 ? 65535 : d);
}

void Pet::setMood(Mood m, uint32_t now, uint32_t holdMs) {
  mood_ = m;
  timed_ = holdMs != 0;
  moodUntil_ = now + holdMs;
  step_ = 0;
  stepAt_ = now;
  extra_ = (m == Mood::Idle) ? rand() % (kBlinkExtraMaxMs + 1) : 0;
}

void Pet::touch(uint32_t now) {
  lastInput_ = now;
  if (mood_ == Mood::Sleepy) {
    setMood(Mood::Idle, now, 0);
    woke_ = true;
  }
}

void Pet::acknowledge(uint32_t now) {
  if (mood_ == Mood::Happy || mood_ == Mood::Curious) setMood(Mood::Idle, now, 0);
}

void Pet::event(PetEvent e, uint32_t now) {
  switch (e) {
    case PetEvent::Boot:
      lastInput_ = now;
      setMood(Mood::Idle, now, 0);
      started_ = true;
      break;
    case PetEvent::HelpOpened:
      lastInput_ = now;
      setMood(Mood::Curious, now, kCuriousMs);
      break;
    case PetEvent::MissionComplete:
    case PetEvent::Celebrate:
      lastInput_ = now;
      setMood(Mood::Happy, now, kHappyMs);
      break;
    case PetEvent::NoteSaved:
      lastInput_ = now;
      setMood(Mood::Happy, now, 3000);
      break;
    case PetEvent::FocusDone:
      lastInput_ = now;  // announcing wakes Rizzler even from sleepy
      setMood(Mood::Happy, now, kAnnounceMs);
      break;
    case PetEvent::Discover:
      lastInput_ = now;
      setMood(Mood::Happy, now, 2500);
      break;
    case PetEvent::Win:
      lastInput_ = now;
      setMood(Mood::Happy, now, 15000);
      break;
  }
}

int Pet::bobFor(uint32_t now) const {
  static const int8_t idle[4] = {0, -1, -1, 0};
  static const int8_t curious[4] = {0, 0, -1, 0};
  static const int8_t happy[4] = {0, -2, 0, -1};
  static const int8_t sleepy[4] = {0, 0, 1, 1};
  static const uint16_t period[4] = {700, 500, 160, 1100};
  static const int8_t *tab[4] = {idle, curious, happy, sleepy};
  int m = (int)mood_;
  return tab[m][(now / period[m]) & 3];
}

bool Pet::tick(uint32_t now) {
  if (!started_) {
    started_ = true;
    lastInput_ = now;
    stepAt_ = now;
  }
  int before = frame(), bobBefore = bob_;
  if (timed_ && (int32_t)(now - moodUntil_) >= 0) setMood(Mood::Idle, now, 0);
  if (mood_ != Mood::Sleepy && !timed_ && (uint32_t)(now - lastInput_) >= sleepAfter_) setMood(Mood::Sleepy, now, 0);
  int guard = 0;
  while (true) {
    uint32_t d = stepDuration();
    if ((uint32_t)(now - stepAt_) < d) break;
    stepAt_ += d;
    step_ = (uint8_t)((step_ + 1) % clips_[(int)mood_].count);
    if (step_ == 0 && mood_ == Mood::Idle) extra_ = rand() % (kBlinkExtraMaxMs + 1);
    if (++guard > 8) {  // the loop was stalled for a long time: do not replay history
      stepAt_ = now;
      break;
    }
  }
  bob_ = bobFor(now);
  return frame() != before || bob_ != bobBefore;
}

int Pet::frame() const { return clips_[(int)mood_].first + step_; }

// ---- Dialogue --------------------------------------------------------------------------------------------------------

static const char *const GREET[] = {
    "Back already? Good. I was getting bored.",
    "Booted up. Try not to break anything.",
    "Offline and unbothered. My favourite mode.",
    "No Wi-Fi? No problem. I bring my own chaos.",
    "Pocket partner reporting for duty. Mostly.",
};
static const char *const WAKE[] = {
    "I wasn't sleeping. I was buffering.",
    "Hm? Oh. You're back.",
    "Five more minutes... fine, I'm up.",
    "Eyes open. Mischief loading.",
};
static const char *const CHATTER[] = {
    "Psst. A case file is waiting in Missions.",
    "Notes don't write themselves. Rude.",
    "Hydrate. Stretch. Then back to crime-solving.",
    "A strong password is a long password.",
    "Updates are annoying. Breaches are worse.",
    "Tip: a password manager beats a sticky note.",
    "Public Wi-Fi? I'd survey it before joining.",
    "Two-step login: tiny hassle, huge shield.",
};
static const char *const HELP[] = {
    "Curious? Same. Let's read the controls.",
    "Ooh, a manual. Riveting.",
    "Esc goes back, Opt goes home. Easy.",
};
static const char *const MISSION_DONE[] = {
    "Case closed. I'd say I'm proud, but I'm cheeky.",
    "Nailed it. The attacker never stood a chance.",
    "That's how a pro does it. Screenshot optional.",
};
static const char *const MISSION_TOUGH[] = {
    "Not your best. The evidence was right there, though.",
    "Rematch? The logs aren't going anywhere.",
    "Close. Read the logs again - they talk.",
};
static const char *const NOTE_SAVED[] = {
    "Saved. Your memory could never.",
    "Note saved. Future you says thanks.",
    "Written down. Smart move.",
};
static const char *const FOCUS_START[] = {
    "Focus mode. I'll keep quiet. Mostly.",
    "Timer's on. Go be productive.",
    "Clock's ticking. Make it count.",
};
static const char *const FOCUS_DONE[] = {
    "Time! Stretch, sip water, brag a little.",
    "Focus block done. Nicely done, human.",
    "Ding! Break time. You earned it.",
};
static const char *const MILESTONE[] = {
    "New milestone unlocked. Look at you go.",
    "Achievement unlocked. I knew it.",
    "Another one for the trophy shelf.",
};
static const char *const DISCOVER[] = {
    "Ooh. Write that down.",
    "That's a clue. I can smell it.",
    "Good eye. Keep pulling that thread.",
    "Found something. Suspiciously easy.",
    "Another piece of the puzzle.",
};
static const char *const FLAG_WIN[] = {
    "YAYYY! Flag captured. I knew you could.",
    "Flag accepted. Cheeky and correct.",
    "That's the one. Victory dance, now.",
};
static const char *const FLAG_WRONG[] = {
    "Nope. A flag looks like FLAG{...}.",
    "Not that one. Re-read what you found.",
    "Close, maybe? Check spelling and case.",
    "Wrong flag. No penalty. Try again.",
};
static const char *const OYSTER_OPEN[] = {
    "Asking Oyster? Bold. I'll stay close.",
    "Oyster knows lots. Ask it nicely.",
    "I'm the offline one. Oyster is online.",
};
static const char *const PANEL[] = {
    "You rang?",
    "Need something, partner?",
    "Partner in crime, reporting in.",
    "Ask. Or just admire me.",
};

struct Bank {
  const char *const *lines;
  int n;
};
#define BANK(a) {a, (int)(sizeof(a) / sizeof(a[0]))}
static const Bank BANKS[kSayCount] = {BANK(GREET),       BANK(WAKE),       BANK(CHATTER),   BANK(HELP),       BANK(MISSION_DONE), BANK(MISSION_TOUGH),
                               BANK(NOTE_SAVED),  BANK(FOCUS_START), BANK(FOCUS_DONE), BANK(MILESTONE), BANK(PANEL),
                               BANK(DISCOVER),    BANK(FLAG_WIN),    BANK(FLAG_WRONG), BANK(OYSTER_OPEN)};

int Dialogue::bankSize(Say s) { return BANKS[(int)s].n; }
const char *Dialogue::line(Say s, int i) { return BANKS[(int)s].lines[i]; }

const char *Dialogue::pick(Say s) {
  const Bank &b = BANKS[(int)s];
  int &last = lastIdx_[(int)s];
  int idx = -1;
  for (int tries = 0; tries < 8 && idx < 0; tries++) {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    int c = (int)(rng_ % (uint32_t)b.n);
    if (c != last && b.lines[c] != lastLine_) idx = c;
  }
  for (int c = 0; idx < 0 && c < b.n; c++)
    if (c != last && b.lines[c] != lastLine_) idx = c;
  if (idx < 0) idx = (last + 1) % b.n;
  last = idx;
  lastLine_ = b.lines[idx];
  return lastLine_;
}

bool mayVolunteer(Say s, Talk level) {
  switch (level) {
    case Talk::Chatty: return true;
    case Talk::Quiet: return s == Say::MissionDone || s == Say::MissionTough || s == Say::FocusDone || s == Say::Milestone || s == Say::NoteSaved || s == Say::FlagWin;
    case Talk::Silent: return s == Say::FocusDone;  // a functional alert, not chatter
  }
  return false;
}

// ---- Progress --------------------------------------------------------------------------------------------------------

static const char *const MS_NAMES[MS_COUNT] = {"First flag captured", "S-rank hacker", "Won without hints", "First focus block", "Five focus blocks", "Five notes saved", "All three levels", "Asked Oyster"};
const char *milestoneName(int i) { return (i >= 0 && i < MS_COUNT) ? MS_NAMES[i] : ""; }

char rankFor(int score) { return score >= 90 ? 'S' : score >= 75 ? 'A' : score >= 55 ? 'B' : 'C'; }

static uint32_t grant(Progress &p, uint32_t add) {
  uint32_t fresh = add & ~p.flags;
  p.flags |= add;
  return fresh;
}

uint32_t Progress::onCaseClosed(int score, char rank, int hintsUsed) {
  if (score < 0) score = 0;
  if ((uint32_t)score > bestScore) {
    bestScore = (uint32_t)score;
    bestRank = rank;
  }
  casesClosed++;
  uint32_t add = 1u << MS_FIRST_CASE;
  if (rank == 'S') add |= 1u << MS_S_RANK;
  if (hintsUsed == 0) add |= 1u << MS_NO_HINTS;
  return grant(*this, add);
}

uint32_t Progress::onAllLevelsDone() { return grant(*this, 1u << MS_ALL_LEVELS); }

uint32_t Progress::onOysterAsked() {
  oysterAsked++;
  return grant(*this, 1u << MS_ASKED_OYSTER);
}

uint32_t Progress::onFocusDone(uint32_t minutes) {
  focusSessions++;
  focusMinutes += minutes;
  uint32_t add = 1u << MS_FIRST_FOCUS;
  if (focusSessions >= 5) add |= 1u << MS_FOCUS_5;
  return grant(*this, add);
}

uint32_t Progress::onNoteSaved() {
  notesSaved++;
  return notesSaved >= 5 ? grant(*this, 1u << MS_NOTES_5) : 0;
}

int Progress::earned() const {
  int n = 0;
  for (int i = 0; i < MS_COUNT; i++) n += (flags >> i) & 1u;
  return n;
}

std::string Progress::serialize() const {
  return "v2," + std::to_string(casesClosed) + "," + std::to_string(bestScore) + "," + std::string(1, bestRank) + "," +
         std::to_string(focusSessions) + "," + std::to_string(focusMinutes) + "," + std::to_string(notesSaved) + "," + std::to_string(flags) + "," + std::to_string(oysterAsked);
}

static bool num(const std::string &t, uint32_t maxV, uint32_t &out) {
  if (t.empty() || t.size() > 9) return false;
  for (char c : t)
    if (c < '0' || c > '9') return false;
  uint32_t v = (uint32_t)std::strtoul(t.c_str(), nullptr, 10);
  if (v > maxV) return false;
  out = v;
  return true;
}

Progress Progress::parse(const std::string &s) {
  Progress p;
  std::vector<std::string> t;
  size_t a = 0;
  while (true) {
    size_t b = s.find(',', a);
    t.push_back(s.substr(a, b == std::string::npos ? std::string::npos : b - a));
    if (b == std::string::npos) break;
    a = b + 1;
  }
  bool v2 = t.size() == 9 && t[0] == "v2";
  if (!v2 && !(t.size() == 8 && t[0] == "v1")) return p;  // v1 (before levels and chat) is still read
  num(t[1], 1000000, p.casesClosed);
  num(t[2], 100, p.bestScore);
  if (t[3].size() == 1 && std::strchr("SABC-", t[3][0])) p.bestRank = t[3][0];
  num(t[4], 1000000, p.focusSessions);
  num(t[5], 10000000, p.focusMinutes);
  num(t[6], 1000000, p.notesSaved);
  uint32_t f = 0;
  if (num(t[7], 0xFFFFFFu, f)) p.flags = f & ((1u << MS_COUNT) - 1);
  if (v2) num(t[8], 1000000, p.oysterAsked);
  return p;
}

}  // namespace dk
