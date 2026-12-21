// Rizzler's behaviour, with no Arduino/ESP headers so it is unit-tested on the host (pio test -e native).
//   Pet       : mood state machine + non-blocking, elapsed-time animation (frame index and 1-px bob offset)
//   Dialogue  : short local lines, never the same line twice in a row, gated by the talkativeness setting
//   Progress  : milestones and counters that persist across restarts (no feeding, no punishment for absence)
#pragma once
#include <cstdint>
#include <string>

namespace dk {

enum class Mood : uint8_t { Idle = 0, Curious = 1, Happy = 2, Sleepy = 3 };  // same order as animation.json states

struct ClipTiming {
  uint8_t first;     // index of the clip's first frame in the 16-frame set
  uint8_t count;     // frames in the clip (4)
  uint16_t ms[4];    // per-frame durations
};

enum class PetEvent : uint8_t { Boot, HelpOpened, MissionComplete, NoteSaved, FocusDone, Celebrate, Discover, Win };

class Pet {
 public:
  static constexpr uint32_t kSleepAfterMs = 60000;      // no key for a minute -> sleepy
  static constexpr uint32_t kCuriousMs = 6000;          // help / hint curiosity
  static constexpr uint32_t kHappyMs = 8000;            // short celebrations
  static constexpr uint32_t kAnnounceMs = 20000;        // focus-timer announcement lasts until acknowledged or this long
  static constexpr uint32_t kBlinkExtraMaxMs = 2600;    // random extra "eyes open" time so blinks are occasional

  Pet(const ClipTiming *clips, uint32_t seed = 1) : clips_(clips), rng_(seed ? seed : 1) {}

  void event(PetEvent e, uint32_t now);
  void touch(uint32_t now);               // any user input; wakes Rizzler
  void acknowledge(uint32_t now);         // user saw the announcement; calm down
  bool tick(uint32_t now);                // true when frame() or bobY() changed (caller redraws only the pet rectangle)
  void setSleepAfter(uint32_t ms) { sleepAfter_ = ms; }

  Mood mood() const { return mood_; }
  int frame() const;                      // 0..15 index into the frame set
  int bobY() const { return bob_; }       // -2..+1 pixel offset for subtle motion
  bool consumeWoke() { bool w = woke_; woke_ = false; return w; }  // true once after waking from sleepy
  uint32_t lastInput() const { return lastInput_; }

 private:
  void setMood(Mood m, uint32_t now, uint32_t holdMs);
  uint32_t rand();
  uint16_t stepDuration() const;
  int bobFor(uint32_t now) const;

  const ClipTiming *clips_;
  Mood mood_ = Mood::Idle;
  uint32_t moodUntil_ = 0;
  bool timed_ = false;
  uint8_t step_ = 0;
  uint32_t stepAt_ = 0;
  uint32_t extra_ = 0;  // extra hold on the idle "eyes open" step
  uint32_t lastInput_ = 0;
  uint32_t sleepAfter_ = kSleepAfterMs;
  uint32_t rng_;
  int bob_ = 0;
  bool woke_ = false;
  bool started_ = false;
};

// ---- dialogue ---------------------------------------------------------------------------------------------------
enum class Say : uint8_t { Greet, WakeUp, Chatter, Help, MissionDone, MissionTough, NoteSaved, FocusStart, FocusDone, Milestone, Panel,
                           Discover, FlagWin, FlagWrong, OysterOpen };
constexpr int kSayCount = 15;
enum class Talk : uint8_t { Chatty = 0, Quiet = 1, Silent = 2 };

// Whether an UNREQUESTED line of this kind may be shown at the given talkativeness. Requested lines (hints, the Rizzler
// panel) are always allowed and do not go through this.
bool mayVolunteer(Say s, Talk level);

class Dialogue {
 public:
  explicit Dialogue(uint32_t seed = 7) : rng_(seed ? seed : 7) {}
  // Never returns the same line twice in a row for a category, nor the line shown just before (any category).
  const char *pick(Say s);
  static int bankSize(Say s);
  static const char *line(Say s, int i);  // for tests: every line must fit two 38-column rows

 private:
  uint32_t rng_;
  int lastIdx_[kSayCount] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
  const char *lastLine_ = nullptr;
};

// ---- progress and milestones ------------------------------------------------------------------------------------
enum Milestone : uint8_t { MS_FIRST_CASE = 0, MS_S_RANK, MS_NO_HINTS, MS_FIRST_FOCUS, MS_FOCUS_5, MS_NOTES_5, MS_ALL_LEVELS, MS_ASKED_OYSTER, MS_COUNT };
const char *milestoneName(int i);

struct Progress {
  uint32_t casesClosed = 0, bestScore = 0, focusSessions = 0, focusMinutes = 0, notesSaved = 0, flags = 0;  // casesClosed = flags captured
  uint32_t oysterAsked = 0;
  char bestRank = '-';

  // Each returns the milestones newly earned by this event (bitmask), already added to `flags`.
  uint32_t onCaseClosed(int score, char rank, int hintsUsed);   // a flag was captured (every capture counts, repeats too)
  uint32_t onAllLevelsDone();
  uint32_t onOysterAsked();
  uint32_t onFocusDone(uint32_t minutes);
  uint32_t onNoteSaved();
  bool has(Milestone m) const { return (flags >> m) & 1u; }
  int earned() const;

  std::string serialize() const;
  static Progress parse(const std::string &s);  // garbage / truncated / out-of-range input yields defaults for the bad fields
};

char rankFor(int score);  // S >= 90, A >= 75, B >= 55, else C

}  // namespace dk
