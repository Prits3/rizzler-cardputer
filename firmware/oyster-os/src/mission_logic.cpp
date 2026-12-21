#include "mission_logic.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>

#include "rizzler_logic.h"
#include "textutil.h"

namespace dk {

static const char *const COMMANDS[] = {"help", "ls", "cd", "cat", "grep", "chmod", "msgs", "msg", "goals", "case", "hint", "flag", "submit", "clear", "pwd", "whoami", "echo", "exit"};
// Things a real shell would run. They are refused: this is a simulation and nothing here executes anywhere.
static const char *const FORBIDDEN[] = {"sudo", "rm", "ssh", "ping", "nmap", "curl", "wget", "nc", "python", "bash", "sh", "vi", "nano", "mv", "cp",
                                        "kill", "reboot", "shutdown", "wifi", "scp", "telnet", "dd", "mkdir", "touch", "su", "chown"};

static Lines L(char tag, const std::string &s) { return Lines{std::string(1, tag) + s}; }
static void add(Lines &o, char tag, const std::string &s) { o.push_back(std::string(1, tag) + s); }
static bool allDigits(const std::string &s) {
  if (s.empty() || s.size() > 3) return false;
  for (char c : s)
    if (c < '0' || c > '9') return false;
  return true;
}
static uint32_t maskFor(int n) { return n >= 32 ? 0xFFFFFFFFu : n <= 0 ? 0u : ((1u << n) - 1u); }

void Mission::reset() {
  cwd_ = "/";
  clueMask_ = readMask_ = modeMask_ = cmds_ = elapsed_ = wrong_ = 0;
  hints_ = 0;
  for (auto &t : tier_) t = 0;
  flagTier_ = 0;
  for (auto &a : ans_) a = -1;
  submitReq_ = clearReq_ = closed_ = captured_ = false;
  flagOutcome_ = FlagOutcome::None;
  lastList_.clear();
  lastListIsMsgs_ = false;
  announce_.clear();
}

// ---- paths ------------------------------------------------------------------------------------------------------------

std::string Mission::resolve(const std::string &argIn) const {
  std::string arg = lower(trim(argIn));
  std::vector<std::string> parts;
  std::string base = (!arg.empty() && arg[0] == '/') ? "" : cwd_;
  auto push = [&](const std::string &p) {
    size_t i = 0;
    while (i <= p.size()) {
      size_t j = p.find('/', i);
      std::string seg = p.substr(i, j == std::string::npos ? std::string::npos : j - i);
      if (seg == "..") { if (!parts.empty()) parts.pop_back(); }
      else if (!seg.empty() && seg != ".") parts.push_back(seg);
      if (j == std::string::npos) break;
      i = j + 1;
    }
  };
  push(base);
  push(arg);
  std::string out;
  for (auto &p : parts) out += "/" + p;
  return out.empty() ? "/" : out;
}

bool Mission::isDir(const std::string &abs) const {
  if (abs == "/") return true;
  std::string pre = abs + "/";
  for (int i = 0; i < d_->nfiles; i++)
    if (std::string(d_->files[i].path).rfind(pre, 0) == 0) return true;
  return false;
}

int Mission::fileIndex(const std::string &abs) const {
  for (int i = 0; i < d_->nfiles; i++)
    if (abs == d_->files[i].path) return i;
  return -1;
}

std::vector<std::string> Mission::children(const std::string &dirAbs, bool hidden) const {
  std::string pre = dirAbs == "/" ? "/" : dirAbs + "/";
  std::set<std::string> dirs, files;
  for (int i = 0; i < d_->nfiles; i++) {
    std::string p = d_->files[i].path;
    if (p.rfind(pre, 0) != 0) continue;
    std::string rest = p.substr(pre.size());
    size_t slash = rest.find('/');
    std::string name = slash == std::string::npos ? rest : rest.substr(0, slash);
    if (!hidden && !name.empty() && name[0] == '.') continue;
    if (slash == std::string::npos) files.insert(name);
    else dirs.insert(name + "/");
  }
  std::vector<std::string> out(dirs.begin(), dirs.end());
  out.insert(out.end(), files.begin(), files.end());
  return out;
}

bool Mission::hasHidden(const std::string &dirAbs) const { return children(dirAbs, true).size() != children(dirAbs, false).size(); }

std::string Mission::prompt() const { return std::string(d_->user) + ":" + cwd_ + "$ "; }

// ---- objectives ---------------------------------------------------------------------------------------------------------

int Mission::clueCount() const {
  int n = 0;
  for (int i = 0; i < d_->nclues; i++) n += (clueMask_ >> i) & 1u;
  return n;
}

int Mission::unreadCount() const {
  int n = 0;
  for (int i = 0; i < d_->nmsgs; i++) n += !((readMask_ >> i) & 1u);
  return n;
}

static void announceClue(const CaseData &d, int i, int count, Lines &out, Lines &announce) {
  char b[48];
  std::snprintf(b, sizeof b, "Objective %d/%d: ", count, d.nclues);
  add(out, '+', std::string(b) + d.clues[i].summary);
  add(announce, '+', d.clues[i].summary);
}

void Mission::unlockFromLine(const std::string &line, int src, Lines &out) {
  std::string low = lower(line);
  for (int i = 0; i < d_->nclues; i++) {
    if ((clueMask_ >> i) & 1u) continue;
    const CaseClue &c = d_->clues[i];
    if (c.file == kEvent || c.file != src) continue;
    if (low.find(c.phrase) == std::string::npos) continue;
    clueMask_ |= 1u << i;
    announceClue(*d_, i, clueCount(), out, announce_);
  }
}

void Mission::event(const std::string &key, Lines &out) {
  for (int i = 0; i < d_->nclues; i++) {
    if ((clueMask_ >> i) & 1u) continue;
    const CaseClue &c = d_->clues[i];
    if (c.file != kEvent || key != c.phrase) continue;
    clueMask_ |= 1u << i;
    announceClue(*d_, i, clueCount(), out, announce_);
  }
}

Lines Mission::evidenceBoard() const {
  Lines o;
  char b[64];
  std::snprintf(b, sizeof b, "OBJECTIVES %d/%d  hints %d", clueCount(), d_->nclues, hints_);
  add(o, ' ', b);
  for (int i = 0; i < d_->nclues; i++) {
    bool f = (clueMask_ >> i) & 1u;
    add(o, f ? '+' : '#', std::string(f ? "[x] " : "[ ] ") + (f ? d_->clues[i].summary : d_->clues[i].goal));
  }
  add(o, captured_ ? '+' : '#', std::string(captured_ ? "[x] " : "[ ] ") + (captured_ ? "Flag captured" : "Capture the flag"));
  if (!captured_ && clueCount() == d_->nclues) add(o, '#', "Find the flag, then: flag FLAG{...}");
  else if (captured_ && d_->nqs > 0 && !closed_) add(o, '#', "Debrief open: type submit for bonus points.");
  return o;
}

Lines Mission::briefing() const {
  Lines o;
  for (auto &l : wrapText(d_->briefing, 38)) add(o, ' ', l);
  return o;
}

// ---- display ------------------------------------------------------------------------------------------------------------

void Mission::showFile(int idx, Lines &out) {
  const CaseFile &f = d_->files[idx];
  add(out, '#', std::string(f.path).substr(1));
  for (auto &l : wrapText(f.text, 38)) {
    add(out, ' ', l);
    unlockFromLine(l, idx, out);
  }
}

void Mission::showMsg(int idx, Lines &out) {
  const CaseMsg &m = d_->msgs[idx];
  readMask_ |= 1u << idx;
  add(out, '#', std::string("message ") + std::to_string(idx + 1));
  add(out, ' ', std::string("From: ") + m.from);
  add(out, ' ', std::string("Time: ") + m.when);
  add(out, ' ', std::string("Subj: ") + m.subject);
  int key = -(idx + 1);
  std::string hdr = std::string(m.from) + " " + m.subject;
  unlockFromLine(hdr, key, out);
  for (auto &l : wrapText(m.body, 38)) {
    add(out, ' ', l);
    unlockFromLine(l, key, out);
  }
}

void Mission::listEntries(const std::string &dirAbs, bool all, bool lng, Lines &out) {
  auto ch = children(dirAbs, all);
  lastList_.clear();
  lastListIsMsgs_ = false;
  std::string pre = dirAbs == "/" ? "/" : dirAbs + "/";
  char b[96];
  for (size_t i = 0; i < ch.size(); i++) {
    std::string abs = pre + ch[i];
    bool isD = !abs.empty() && abs.back() == '/';
    if (isD) abs.pop_back();
    lastList_.push_back(abs);
    if (!lng) {
      std::snprintf(b, sizeof b, "%2d %s", (int)i + 1, ch[i].c_str());
    } else if (isD) {
      std::snprintf(b, sizeof b, "%2d drwxr-xr-x %-7s %4s %s", (int)i + 1, clip(d_->user, 7).c_str(), "-", ch[i].c_str());
    } else {
      int fi = fileIndex(abs);
      bool ok = fi >= 0 && readable(fi);
      bool root = fi >= 0 && d_->files[fi].mode == FM_ROOT;
      std::snprintf(b, sizeof b, "%2d %s %-7s %4d %s", (int)i + 1, ok ? "-rw-r--r--" : "----------", root ? "root" : clip(d_->user, 7).c_str(),
                    fi >= 0 ? (int)std::strlen(d_->files[fi].text) : 0, ch[i].c_str());
    }
    add(out, isD ? '#' : ' ', b);
  }
  if (ch.empty()) add(out, '#', "(empty)");
}

// ---- hints -------------------------------------------------------------------------------------------------------------
// Progressive: each request for the same objective gives the next, more specific tier (nudge, where, what to type).
// The flag itself is never part of any hint.

Lines Mission::doHint() {
  Lines o;
  if (captured_) {
    add(o, '>', "You already captured the flag.");
    add(o, '>', d_->nqs > 0 && !closed_ ? "Type submit for the debrief. Free." : "Nothing left to hint. Free.");
    return o;
  }
  const char *text = nullptr;
  for (int i = 0; i < d_->nclues && !text; i++) {
    if ((clueMask_ >> i) & 1u) continue;
    uint8_t &t = tier_[i];
    text = d_->clues[i].hint[t < 3 ? t : 2];
    if (t < 2) t++;
  }
  if (!text) {
    text = d_->flagHint[flagTier_ < 3 ? flagTier_ : 2];
    if (flagTier_ < 2) flagTier_++;
  }
  bool charged = hints_ < kMaxHintsCharged;
  hints_++;
  char b[64];
  std::snprintf(b, sizeof b, "Hint %d (%s):", hints_, charged ? "-5 pts" : "free");
  add(o, '>', b);
  add(o, '>', text);
  return o;
}

// ---- flag ---------------------------------------------------------------------------------------------------------------

// "FLAG{abc}" or "abc" -> "abc". Returns false when it starts like a flag but is not closed.
static bool flagInner(const std::string &raw, std::string &inner) {
  std::string t = trim(raw);
  std::string low = lower(t);
  if (low.rfind("flag{", 0) == 0) {
    if (t.back() != '}') return false;
    inner = t.substr(5, t.size() - 6);
    return true;
  }
  inner = t;
  return true;
}

Lines Mission::doFlag(const std::string &arg) {
  Lines o;
  std::string inner, want;
  flagInner(d_->flag, want);
  if (trim(arg).empty()) {
    add(o, '!', "usage: flag FLAG{...}");
    add(o, '#', "A flag looks like FLAG{some_words}.");
    flagOutcome_ = FlagOutcome::BadFormat;
    return o;
  }
  if (!flagInner(arg, inner) || inner.empty()) {
    add(o, '!', "That is not a complete flag.");
    add(o, '#', "Flags look like FLAG{...} with a } at the end.");
    flagOutcome_ = FlagOutcome::BadFormat;
    return o;
  }
  if (inner == want) {
    if (captured_) {
      add(o, '+', "Already captured. Same flag, nice.");
      flagOutcome_ = FlagOutcome::Repeat;
      return o;
    }
    captured_ = true;
    flagOutcome_ = FlagOutcome::Accepted;
    add(o, '+', "FLAG ACCEPTED!");
    add(o, '+', d_->flag);
    return o;
  }
  wrong_++;
  flagOutcome_ = FlagOutcome::Wrong;
  if (lower(inner) == lower(want)) add(o, '!', "So close. Flags are case-sensitive.");
  else add(o, '!', "Wrong flag.");
  add(o, '#', std::string("Wrong tries so far: ") + std::to_string(wrong_) + " (no penalty)");
  return o;
}

// ---- chmod ---------------------------------------------------------------------------------------------------------------

// 1: lets the owner read, 0: takes read away or changes nothing useful, -1: not a valid mode
static int grantsRead(const std::string &m) {
  if (m.size() == 3 && m[0] >= '0' && m[0] <= '7' && m[1] >= '0' && m[1] <= '7' && m[2] >= '0' && m[2] <= '7') return (m[0] - '0') & 4 ? 1 : 0;
  size_t i = 0;
  bool owner = false, any = false;
  while (i < m.size() && std::strchr("ugoa", m[i])) { owner |= m[i] == 'u' || m[i] == 'a'; any = true; i++; }
  if (i >= m.size() || !std::strchr("+-=", m[i])) return -1;
  char op = m[i++];
  if (i >= m.size()) return -1;
  bool r = false;
  for (; i < m.size(); i++) {
    if (!std::strchr("rwx", m[i])) return -1;
    r |= m[i] == 'r';
  }
  if (!any) owner = true;
  return (op != '-' && r && owner) ? 1 : 0;
}

Lines Mission::doChmod(const std::vector<std::string> &w) {
  Lines o;
  if (w.size() < 3) {
    add(o, '!', "usage: chmod +r <file>   (or 644)");
    add(o, '#', "ls -l shows who may read what.");
    return o;
  }
  std::string mode = lower(w[1]);
  int g = grantsRead(mode);
  if (g < 0) return L('!', "chmod: invalid mode '" + w[1] + "'. Try +r or 644.");
  std::string t = resolve(w[2]);
  if (allDigits(w[2]) && !lastListIsMsgs_) {
    size_t n = (size_t)std::atoi(w[2].c_str());
    if (n >= 1 && n <= lastList_.size()) t = lastList_[n - 1];
  }
  int idx = fileIndex(t);
  if (idx < 0) return L('!', isDir(t) ? "chmod: folders are not needed here." : "chmod: no such file: " + w[2]);
  const CaseFile &f = d_->files[idx];
  std::string name = t.substr(t.rfind('/') + 1);
  if (f.mode == FM_ROOT) {
    add(o, '!', "chmod: " + name + ": operation not permitted");
    add(o, '#', "It belongs to root, not to you.");
    return o;
  }
  if (g != 1) {
    add(o, '#', "That would not let you read it. Nothing changed.");
    return o;
  }
  if (readable(idx)) return L('#', name + " is already readable. Nothing to change.");
  modeMask_ |= 1u << idx;
  add(o, ' ', "mode of '" + name + "' changed:");
  add(o, ' ', "---------- -> -rw-r--r--");
  event("chmod:" + t, o);
  return o;
}

// ---- ls ------------------------------------------------------------------------------------------------------------------

Lines Mission::doLs(const std::vector<std::string> &w) {
  Lines out;
  bool all = false, lng = false;
  std::string pathArg;
  for (size_t i = 1; i < w.size(); i++) {
    if (w[i].size() > 1 && w[i][0] == '-') {
      for (size_t k = 1; k < w[i].size(); k++) {
        if (w[i][k] == 'a') all = true;
        else if (w[i][k] == 'l') lng = true;
        else return L('!', std::string("ls: unknown option -") + w[i][k] + "  (try -a or -l)");
      }
    } else if (pathArg.empty()) {
      pathArg = w[i];
    }
  }
  std::string t = resolve(pathArg);
  if (allDigits(pathArg) && !lastListIsMsgs_) {
    size_t n = (size_t)std::atoi(pathArg.c_str());
    if (n >= 1 && n <= lastList_.size()) t = lastList_[n - 1];
  }
  if (fileIndex(t) >= 0) { add(out, ' ', t.substr(1)); return out; }
  if (!isDir(t)) return L('!', "no such folder: " + pathArg);
  bool hidden = all && hasHidden(t);
  listEntries(t, all, lng, out);
  if (!all && hasHidden(t)) add(out, '#', "(some entries are hidden)");
  if (hidden) event("ls-a", out);
  if (lng) event("ls-l", out);
  return out;
}

// ---- commands -----------------------------------------------------------------------------------------------------------

Lines Mission::run(const std::string &lineIn) {
  Lines out;
  std::string line = sanitizeAscii(lineIn);
  auto w = splitWords(line);
  if (w.empty()) return out;
  cmds_++;
  std::string cmd = lower(w[0]);
  auto arg = [&](size_t i) { return i < w.size() ? w[i] : std::string(); };

  // a bare flag typed at the prompt is a submission
  if (cmd.rfind("flag{", 0) == 0) return doFlag(trim(line));

  if (cmd == "help") {
    add(out, ' ', "ls [-a -l]   list (-a hidden, -l modes)");
    add(out, ' ', "cd <dir>     enter a folder (cd ..)");
    add(out, ' ', "cat <file>   read it (cat 3 works too)");
    add(out, ' ', "grep <word>  search every file");
    add(out, ' ', "chmod +r <f> make your file readable");
    if (d_->nmsgs > 0) add(out, ' ', "msgs / msg N list and read messages");
    add(out, ' ', "goals        objectives and progress");
    add(out, ' ', "hint         ask Rizzler (-5 pts each)");
    add(out, ' ', "flag FLAG{x} submit what you found");
    if (d_->nqs > 0) add(out, ' ', "submit       debrief quiz after the flag");
    add(out, '#', "Tab completes. Fn+; . = history.");
    return out;
  }
  if (cmd == "ls" || cmd == "dir") return doLs(w);
  if (cmd == "cd") {
    if (w.size() < 2) { cwd_ = "/"; return out; }
    std::string t = resolve(arg(1));
    if (allDigits(arg(1)) && !lastListIsMsgs_) {
      size_t n = (size_t)std::atoi(arg(1).c_str());
      if (n >= 1 && n <= lastList_.size()) t = lastList_[n - 1];
    }
    if (isDir(t)) { cwd_ = t; return out; }
    if (fileIndex(t) >= 0) return L('!', "not a folder: " + arg(1));
    return L('!', "no such folder: " + arg(1));
  }
  if (cmd == "pwd") return L(' ', cwd_);
  if (cmd == "whoami") return L(' ', std::string(d_->user) + " (a simulated shell)");
  if (cmd == "echo") {
    std::string rest;
    for (size_t i = 1; i < w.size(); i++) rest += (i > 1 ? " " : "") + w[i];
    return L(' ', rest);
  }
  if (cmd == "exit" || cmd == "quit") return L('#', "Press Esc to leave. Progress is saved.");
  if (cmd == "clear" || cmd == "cls") { clearReq_ = true; return out; }
  if (cmd == "chmod") return doChmod(w);
  if (cmd == "flag") {
    std::string rest;
    size_t at = line.find(' ');
    if (at != std::string::npos) rest = trim(line.substr(at + 1));
    return doFlag(rest);
  }
  if (cmd == "cat" || cmd == "less" || cmd == "more" || cmd == "type") {
    if (w.size() < 2) return L('!', "usage: cat <file>   (try ls)");
    std::string t = resolve(arg(1));
    if (allDigits(arg(1)) && !lastListIsMsgs_) {
      size_t n = (size_t)std::atoi(arg(1).c_str());
      if (n >= 1 && n <= lastList_.size()) t = lastList_[n - 1];
    }
    int idx = fileIndex(t);
    if (idx < 0) return L('!', isDir(t) ? "that is a folder: use ls or cd" : "no such file: " + arg(1));
    if (!readable(idx)) {
      std::string name = t.substr(t.rfind('/') + 1);
      add(out, '!', "cat: " + name + ": permission denied");
      add(out, '#', d_->files[idx].mode == FM_ROOT ? "mode ----------  owner root" : "mode ----------  owner you. Try ls -l");
      event("denied", out);
      return out;
    }
    showFile(idx, out);
    return out;
  }
  if ((cmd == "msgs" || cmd == "mail") && d_->nmsgs > 0) {
    lastList_.clear();
    lastListIsMsgs_ = true;
    char b[96];
    for (int i = 0; i < d_->nmsgs; i++) {
      bool unread = !((readMask_ >> i) & 1u);
      std::snprintf(b, sizeof b, "%2d%c %s %-11s %s", i + 1, unread ? '*' : ' ', d_->msgs[i].when, clip(d_->msgs[i].from, 11).c_str(),
                    clip(d_->msgs[i].subject, 15).c_str());
      add(out, unread ? ' ' : '#', b);
    }
    add(out, '#', "* = unread. Read one with: msg 1");
    return out;
  }
  if (cmd == "msg" && d_->nmsgs > 0) {
    if (!allDigits(arg(1))) return L('!', "usage: msg <number>   (try msgs)");
    int n = std::atoi(arg(1).c_str());
    if (n < 1 || n > d_->nmsgs) return L('!', "no such message: " + arg(1));
    showMsg(n - 1, out);
    return out;
  }
  if (cmd == "grep" || cmd == "find") {
    if (w.size() < 2) return L('!', "usage: grep <word> [folder]");
    std::string term = lower(w[1]);
    std::string scope = w.size() > 2 ? resolve(w[2]) : "/";
    if (w.size() > 2 && !isDir(scope) && fileIndex(scope) < 0) return L('!', "no such place: " + w[2]);
    int shown = 0, total = 0, skipped = 0;
    const int kMax = 9;
    auto emit = [&](const std::string &label, const std::string &text, int src) {
      total++;
      if (shown >= kMax) return;
      shown++;
      add(out, ' ', label + ": " + text);
      unlockFromLine(text, src, out);
    };
    for (int i = 0; i < d_->nfiles; i++) {
      std::string p = d_->files[i].path;
      if (!(scope == "/" || p == scope || p.rfind(scope + "/", 0) == 0)) continue;
      if (!readable(i)) { skipped++; continue; }
      for (auto &l : wrapText(d_->files[i].text, 38))
        if (lower(l).find(term) != std::string::npos) emit(p.substr(p.rfind('/') + 1), trim(l), i);
    }
    if (scope == "/") {
      for (int i = 0; i < d_->nmsgs; i++)
        for (auto &l : wrapText(std::string(d_->msgs[i].from) + " | " + d_->msgs[i].subject + "\n" + d_->msgs[i].body, 38))
          if (lower(l).find(term) != std::string::npos) emit("msg" + std::to_string(i + 1), trim(l), -(i + 1));
    }
    if (total == 0) add(out, '#', "no matches for '" + w[1] + "'");
    if (total > shown) add(out, '#', "... " + std::to_string(total - shown) + " more. Narrow it down.");
    if (skipped) add(out, '#', std::to_string(skipped) + " unreadable file(s) skipped (permissions)");
    return out;
  }
  if (cmd == "goals" || cmd == "case" || cmd == "board" || cmd == "status" || cmd == "obj") return evidenceBoard();
  if (cmd == "hint" || cmd == "help-me") return doHint();
  if (cmd == "submit" || cmd == "conclude") {
    if (d_->nqs == 0) return L('#', "Nothing to submit here. Capture it: flag FLAG{...}");
    if (!captured_) return L('#', "Capture the flag first. Then the debrief opens.");
    submitReq_ = true;
    return L('#', "Opening the debrief...");
  }
  for (const char *f : FORBIDDEN)
    if (cmd == f) {
      add(out, '!', "access denied: simulated shell.");
      add(out, '#', "(Nothing real is touched.)");
      return out;
    }
  return L('!', "unknown command '" + w[0] + "'. Try help.");
}

// ---- completion ---------------------------------------------------------------------------------------------------------

static std::string commonPrefix(const std::vector<std::string> &v) {
  if (v.empty()) return "";
  std::string p = v[0];
  for (auto &s : v) {
    size_t i = 0;
    while (i < p.size() && i < s.size() && p[i] == s[i]) i++;
    p.resize(i);
  }
  return p;
}

std::string Mission::complete(const std::string &line, std::vector<std::string> *options) const {
  if (options) options->clear();
  size_t sp = line.find_last_of(' ');
  bool firstWord = sp == std::string::npos;
  std::string head = firstWord ? "" : line.substr(0, sp + 1);
  std::string word = firstWord ? line : line.substr(sp + 1);
  std::string lw = lower(word);
  std::vector<std::string> cands;
  if (firstWord) {
    for (const char *c : COMMANDS)
      if (std::string(c).rfind(lw, 0) == 0) cands.push_back(c);
  } else {
    std::string cmd = lower(splitWords(line)[0]);
    if (cmd != "cat" && cmd != "ls" && cmd != "cd" && cmd != "grep" && cmd != "chmod") return line;
    size_t slash = lw.find_last_of('/');
    std::string dirPart = slash == std::string::npos ? "" : lw.substr(0, slash + 1);
    std::string namePart = slash == std::string::npos ? lw : lw.substr(slash + 1);
    std::string dirAbs = dirPart.empty() ? cwd_ : resolve(dirPart);
    if (!isDir(dirAbs)) return line;
    bool showHidden = !namePart.empty() && namePart[0] == '.';  // hidden names complete only when you start with a dot
    for (auto &c : children(dirAbs, showHidden))
      if (c.rfind(namePart, 0) == 0 && (cmd != "cd" || c.back() == '/')) cands.push_back(dirPart + c);
  }
  if (cands.empty()) return line;
  std::string cp = commonPrefix(cands);
  if (cands.size() == 1) return head + cands[0] + (firstWord ? " " : "");
  if (options) *options = cands;
  return head + (cp.size() > word.size() ? cp : word);
}

// ---- scoring ---------------------------------------------------------------------------------------------------------

bool Mission::allAnswered() const {
  for (int i = 0; i < d_->nqs && i < 4; i++)
    if (ans_[i] < 0) return false;
  return true;
}

Result Mission::score() const {
  Result r;
  int right = 0;
  for (int i = 0; i < d_->nqs && i < 4; i++) {
    r.answered[i] = ans_[i] >= 0;
    r.right[i] = ans_[i] == (int)d_->qs[i].correct;
    right += r.right[i];
  }
  r.captured = captured_;
  r.objFound = clueCount();
  r.objTotal = d_->nclues;
  r.flagPts = captured_ ? d_->flagPts : 0;
  r.objPts = d_->nclues > 0 ? (int)d_->objPts * r.objFound / d_->nclues : 0;
  double tf = elapsed_ <= d_->fastMs ? 1.0 : elapsed_ >= d_->slowMs ? 0.0 : (double)(d_->slowMs - elapsed_) / (double)(d_->slowMs - d_->fastMs);
  r.speedPts = captured_ ? (int)(tf * d_->speedPts + 0.5) : 0;  // no speed credit until the flag is in
  r.debriefPts = right * d_->qPts;
  r.hintPenalty = hintsCharged() * kHintCost;
  int t = r.flagPts + r.objPts + r.speedPts + r.debriefPts - r.hintPenalty;
  r.total = t < 0 ? 0 : t > 100 ? 100 : t;
  r.rank = rankFor(r.total);
  return r;
}

// ---- persistence -------------------------------------------------------------------------------------------------------

std::string Mission::serialize() const {
  std::string a;
  for (int8_t v : ans_) a += v < 0 ? '-' : (char)('0' + v);
  std::string tiers;
  for (int i = 0; i < d_->nclues && i < 8; i++) tiers += (char)('0' + tier_[i]);
  if (tiers.empty()) tiers = "-";
  return std::string("m2,") + d_->id + "," + cwd_ + "," + std::to_string(clueMask_) + "," + std::to_string(readMask_) + "," + std::to_string(modeMask_) +
         "," + std::to_string(hints_) + "," + std::to_string(cmds_) + "," + std::to_string(elapsed_) + "," + std::to_string(wrong_) + "," + a + "," +
         (closed_ ? "1" : "0") + (captured_ ? "1" : "0") + "," + tiers + "," + std::to_string(flagTier_);
}

static bool parseU(const std::string &t, uint32_t maxV, uint32_t &out) {
  if (t.empty() || t.size() > 10) return false;
  for (char c : t)
    if (c < '0' || c > '9') return false;
  unsigned long long v = std::strtoull(t.c_str(), nullptr, 10);
  if (v > maxV) return false;
  out = (uint32_t)v;
  return true;
}

bool Mission::restore(const std::string &s) {
  std::vector<std::string> t;
  size_t a = 0;
  while (true) {
    size_t b = s.find(',', a);
    t.push_back(s.substr(a, b == std::string::npos ? std::string::npos : b - a));
    if (b == std::string::npos) break;
    a = b + 1;
  }
  if (t.size() != 14 || t[0] != "m2" || t[1] != d_->id) return false;
  uint32_t cm, rm, mm, hints, cmds, el, wr, ft;
  if (!parseU(t[3], maskFor(d_->nclues), cm) || !parseU(t[4], maskFor(d_->nmsgs), rm) || !parseU(t[5], maskFor(d_->nfiles), mm) || !parseU(t[6], 1000, hints) ||
      !parseU(t[7], 1000000, cmds) || !parseU(t[8], 24u * 3600u * 1000u, el) || !parseU(t[9], 100000, wr) || !parseU(t[13], 2, ft))
    return false;
  if (t[10].size() != 4 || t[11].size() != 2 || (t[11][0] != '0' && t[11][0] != '1') || (t[11][1] != '0' && t[11][1] != '1')) return false;
  int8_t ans[4];
  for (int i = 0; i < 4; i++) {
    char c = t[10][i];
    if (c == '-') ans[i] = -1;
    else if (c >= '0' && c <= '3') ans[i] = (int8_t)(c - '0');
    else return false;
  }
  uint8_t tiers[8] = {0, 0, 0, 0, 0, 0, 0, 0};
  if (t[12] != "-") {
    if ((int)t[12].size() != d_->nclues) return false;
    for (int i = 0; i < d_->nclues; i++) {
      if (t[12][i] < '0' || t[12][i] > '2') return false;
      tiers[i] = (uint8_t)(t[12][i] - '0');
    }
  } else if (d_->nclues != 0) {
    return false;
  }
  std::string cwd = t[2].empty() ? "/" : t[2];
  if (cwd[0] != '/') return false;
  reset();
  clueMask_ = cm;
  readMask_ = rm;
  modeMask_ = mm;
  hints_ = (int)hints;
  cmds_ = cmds;
  elapsed_ = el;
  wrong_ = wr;
  flagTier_ = (uint8_t)ft;
  for (int i = 0; i < 8; i++) tier_[i] = tiers[i];
  for (int i = 0; i < 4; i++) ans_[i] = ans[i];
  closed_ = t[11][0] == '1';
  captured_ = t[11][1] == '1';
  cwd_ = isDir(cwd) ? cwd : "/";
  return true;
}

}  // namespace dk
