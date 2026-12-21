// Level progress for the pocket CTF: unlocks, best scores, points. Pure logic (host-tested), persisted as a short text record.
#pragma once
#include <cstdint>
#include <string>

#include "mission_logic.h"

namespace dk {

struct LevelRec {
  uint8_t best = 0;      // best score 0..100
  char rank = '-';
  bool done = false;     // the flag was captured at least once
  uint16_t wins = 0;     // flags captured on this level (replays count)
};

struct Game {
  LevelRec lv[kLevelCount];
  uint32_t points = 0;   // total points earned; replays only add the improvement over the best score

  bool unlocked(int i) const { return i == 0 || (i > 0 && i < kLevelCount && lv[i - 1].done); }
  int levelsDone() const;
  bool allDone() const { return levelsDone() == kLevelCount; }
  // A flag was accepted (or the score improved, e.g. after the debrief). Returns the points newly awarded (0 for a no-better replay).
  int onScore(int level, int score, char rank, bool newCapture);
  std::string serialize() const;
  static Game parse(const std::string &s);  // garbage / truncated input yields defaults for the bad fields
};

}  // namespace dk
