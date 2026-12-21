// Pocket CTF engine. Everything here is fiction: a tiny shell over an in-memory level (files, logs, permissions). No command ever
// touches the device, the network or a real file. Pure logic (no Arduino headers) so it is unit-tested on the host.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace dk {

// ---- level data (static, lives in flash) ----------------------------------------------------------------------------------
enum FileMode : uint8_t {
  FM_OPEN = 0,    // rw-r--r--, readable
  FM_LOCKED = 1,  // ----------, yours: `chmod +r file` makes it readable
  FM_ROOT = 2,    // ----------, owned by root: chmod is refused, it can never be read
};
struct CaseFile {
  const char *path;  // absolute and lower case: "/logs/vpn.log". A name starting with '.' is hidden from a plain `ls`.
  const char *text;
  uint8_t mode;      // FileMode
};
struct CaseMsg { const char *from, *when, *subject, *body; };

constexpr int8_t kEvent = -100;  // CaseClue::file value: the objective is completed by an event, `phrase` is the event key
// Event keys: "ls-a" (listed a folder that has hidden entries with -a), "ls-l" (used -l), "denied" (hit permission denied),
//             "chmod:<absolute path>" (made that file readable).
struct CaseClue {
  const char *goal;     // what to do, without spoilers (<= 36 chars); shown until it is done
  const char *summary;  // what was found (<= 36 chars)
  const char *phrase;   // case-insensitive; a displayed line containing it completes the objective ...
  int8_t file;          // ... when it comes from this file index (or message index as -(msg+1)); kEvent: `phrase` is an event key
  const char *hint[3];  // progressive: a nudge, then where, then what to type. Never the flag. Each <= 76 chars.
};
struct CaseQuestion {
  const char *q;
  const char *opt[4];
  uint8_t correct;
  const char *why;
};
struct CaseData {
  const char *id, *title, *place, *tagline;  // tagline <= 30 chars (level list)
  const char *skill;                         // what the level teaches, <= 30 chars
  const char *minutes;                       // "about 3 min"
  const char *briefing;                      // multi-line, <= 38 columns per line
  const char *user;                          // shell user name
  const char *flag;                          // "FLAG{...}", validated locally
  const char *flagHint[3];                   // hints for the last step (capturing the flag). Never the flag.
  const CaseFile *files; int nfiles;
  const CaseMsg *msgs; int nmsgs;
  const CaseClue *clues; int nclues;         // <= 8
  const CaseQuestion *qs; int nqs;           // 0 or 4: optional debrief quiz, offered after the flag
  uint8_t flagPts, objPts, speedPts, qPts;   // flagPts + objPts + speedPts + 4 * qPts == 100
  uint32_t fastMs, slowMs;                   // full speed points at <= fastMs, none at >= slowMs
};
constexpr int kLevelCount = 3;
const CaseData &level(int i);              // mission_case.cpp (index clamped)

// ---- output ---------------------------------------------------------------------------------------------------------------
// Each output line starts with a one-character style tag: ' ' normal, '+' new discovery, '!' error, '>' Rizzler hint, '#' dim.
using Lines = std::vector<std::string>;

struct Result {
  bool answered[4] = {false, false, false, false};
  bool right[4] = {false, false, false, false};
  bool captured = false;
  int flagPts = 0, objPts = 0, speedPts = 0, debriefPts = 0, hintPenalty = 0, total = 0;
  char rank = 'C';
  int objFound = 0, objTotal = 0;
};

enum class FlagOutcome : uint8_t { None, Accepted, Repeat, Wrong, BadFormat };

class Mission {
 public:
  static constexpr int kHintCost = 0, kMaxHintsCharged = 3;  // hints are free: nobody is punished for asking

  explicit Mission(const CaseData &d = level(0)) : d_(&d) { reset(); }
  void reset();

  // Runs one command line. Unknown or forbidden commands return an explanatory line; nothing here can fail or crash.
  Lines run(const std::string &line);
  std::string prompt() const;                                   // "intern:/home$ "
  // Tab completion for the last word. Returns the completed line; `options` (if given) receives all candidates when ambiguous.
  std::string complete(const std::string &line, std::vector<std::string> *options = nullptr) const;

  bool takeSubmitRequest() { bool s = submitReq_; submitReq_ = false; return s; }   // `submit`: show the debrief quiz form
  bool takeClear() { bool c = clearReq_; clearReq_ = false; return c; }
  FlagOutcome takeFlagOutcome() { FlagOutcome f = flagOutcome_; flagOutcome_ = FlagOutcome::None; return f; }
  Lines takeAnnouncements() { Lines o; o.swap(announce_); return o; }  // discoveries made while running (for a Rizzler cue)
  Lines evidenceBoard() const;                                         // objectives list
  Lines briefing() const;

  // progress
  int clueCount() const;
  int clueTotal() const { return d_->nclues; }
  int hintsUsed() const { return hints_; }
  int hintsCharged() const { return hints_ < kMaxHintsCharged ? hints_ : kMaxHintsCharged; }
  uint32_t commandCount() const { return cmds_; }
  uint32_t wrongFlags() const { return wrong_; }
  uint32_t elapsedMs() const { return elapsed_; }
  void addTime(uint32_t ms) { if (!captured_) elapsed_ += ms; }          // the clock stops when the flag is accepted
  bool captured() const { return captured_; }
  bool closed() const { return closed_; }                                // debrief quiz submitted
  bool complete() const { return captured_ && (d_->nqs == 0 || closed_); }
  const std::string &cwd() const { return cwd_; }
  int unreadCount() const;

  // debrief quiz (levels with questions, after the flag)
  void setAnswer(int q, int choice) { if (q >= 0 && q < 4) ans_[q] = (int8_t)choice; }
  int answer(int q) const { return (q >= 0 && q < 4) ? ans_[q] : -1; }
  bool allAnswered() const;
  Result score() const;            // pure function of the current state
  void close() { closed_ = true; } // after a submitted debrief

  // persistence ("m2,..." text, tolerant parser)
  std::string serialize() const;
  bool restore(const std::string &s);   // false (state untouched) if the text is not a valid save for this level

  const CaseData &data() const { return *d_; }

 private:
  std::string resolve(const std::string &arg) const;                       // absolute normalized path, "" when invalid
  bool isDir(const std::string &abs) const;
  int fileIndex(const std::string &abs) const;
  bool readable(int idx) const { return d_->files[idx].mode == FM_OPEN || ((modeMask_ >> idx) & 1u); }
  bool hasHidden(const std::string &dirAbs) const;
  std::vector<std::string> children(const std::string &dirAbs, bool hidden) const;  // entries (dirs end with '/')
  void showFile(int idx, Lines &out);
  void showMsg(int idx, Lines &out);
  void unlockFromLine(const std::string &line, int fileOrMsg, Lines &out); // fileOrMsg: >=0 file, <0 -(msg+1)
  void event(const std::string &key, Lines &out);
  Lines doHint();
  Lines doFlag(const std::string &arg);
  Lines doChmod(const std::vector<std::string> &w);
  Lines doLs(const std::vector<std::string> &w);
  void listEntries(const std::string &dirAbs, bool all, bool lng, Lines &out);

  const CaseData *d_;
  std::string cwd_ = "/";
  uint32_t clueMask_ = 0, readMask_ = 0, modeMask_ = 0, cmds_ = 0, elapsed_ = 0, wrong_ = 0;
  int hints_ = 0;
  uint8_t tier_[8] = {0, 0, 0, 0, 0, 0, 0, 0};
  uint8_t flagTier_ = 0;
  int8_t ans_[4] = {-1, -1, -1, -1};
  bool submitReq_ = false, clearReq_ = false, closed_ = false, captured_ = false;
  FlagOutcome flagOutcome_ = FlagOutcome::None;
  std::vector<std::string> lastList_;   // absolute paths of the last `ls` / `msgs`, for numeric shortcuts
  bool lastListIsMsgs_ = false;
  Lines announce_;
};

}  // namespace dk
