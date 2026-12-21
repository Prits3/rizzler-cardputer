// Missions: the pocket CTF. Three offline levels with a fictional terminal, objectives, hints, FLAG{...} submission and scores.
// Everything on these screens is fiction and is labelled GAME in the header.
#include <math.h>

#include <vector>

#include "app.h"
#include "lights.h"
#include "mission_logic.h"
#include "prefs.h"
#include "rizzler.h"
#include "textutil.h"

namespace {

dk::Mission M;       // the level being played (or last played)
int cur = 0;         // its index
bool loadedAny = false;

struct TLine {
  char tag;
  String text;
};
std::vector<TLine> logLines;

uint16_t tagColor(char t) {
  switch (t) {
    case '+': return ui::ACC;
    case '!': return ui::BAD;
    case '>': return ui::GAME;
    case '#': return ui::DIM;
    case 'c': return ui::ACC;
    default: return ui::FG;
  }
}

void appendLine(char tag, const std::string &text) {
  int cols = ui::body().cols;
  for (auto &l : dk::wrapText(text, cols)) logLines.push_back({tag, l.c_str()});
  while (logLines.size() > 300) logLines.erase(logLines.begin());
}

void appendOutput(const dk::Lines &out) {
  for (auto &l : out)
    if (!l.empty()) appendLine(l[0], l.substr(1));
}

void saveMission() {
  if (!missionSave(cur, M.serialize().c_str()) && !P.nvsOk) ui::toast("Progress could not be saved (storage fault).", 4, 5000);
}

// Makes level `i` the current one, restoring its save. A corrupt save starts the level fresh instead of refusing to open.
void loadLevel(int i) {
  i = constrain(i, 0, dk::kLevelCount - 1);
  if (loadedAny && i == cur) return;
  loadedAny = true;
  cur = i;
  M = dk::Mission(dk::level(i));
  logLines.clear();
  String s = missionLoad(i);
  if (s.length() && !M.restore(s.c_str())) {
    M.reset();
    missionClear(i);
  }
}

String elapsedText(const dk::Mission &m) {
  uint32_t s = m.elapsedMs() / 1000;
  char b[12];
  snprintf(b, sizeof b, "%02u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
  return b;
}

bool started(const dk::Mission &m) { return m.commandCount() > 0 || m.elapsedMs() > 5000 || m.captured(); }

String upper(const char *s) {
  String o = s;
  o.toUpperCase();
  return o;
}

// ---- debrief (level 3) ------------------------------------------------------------------------------------------------------------

// Returns true when the player submitted; false if they backed out (answers are kept).
bool debriefFlow() {
  ui::setScreen("mission-debrief");
  const dk::CaseData &d = M.data();
  int q = 0;
  while (q >= 0 && q <= d.nqs) {
    if (ui::homePending()) return false;
    if (q == d.nqs) {  // review
      ui::cv.fillScreen(ui::BG);
      ui::header("DEBRIEF REVIEW", ui::Tag::Game);
      for (int i = 0; i < d.nqs; i++) {
        ui::text(6, 20 + i * 22, String("Q") + (i + 1) + "  " + d.qs[i].q, ui::DIM);
        ui::text(22, 31 + i * 22, String((char)('A' + M.answer(i))) + ": " + d.qs[i].opt[M.answer(i)], ui::FG);
      }
      ui::footer("Ent submit  Esc edit  Opt home");
      ui::flush();
      while (true) {
        ui::Key k;
        if (!ui::pollKey(k)) { delay(10); continue; }
        if (k.t == ui::Key::Enter) { ui::beep(ui::Beep::Select); return true; }
        if (ui::isBack(k)) { if (k.t == ui::Key::Esc) q = d.nqs - 1; else return false; break; }
      }
      continue;
    }
    int sel = M.answer(q) >= 0 ? M.answer(q) : 0;
    bool dirty = true, leave = false;
    while (!leave) {
      if (dirty) {
        char hd[40];
        snprintf(hd, sizeof hd, "DEBRIEF %d/%d", q + 1, d.nqs);
        ui::cv.fillScreen(ui::BG);
        ui::header(hd, ui::Tag::Game);
        auto lines = dk::wrapText(d.qs[q].q, 38);
        for (int i = 0; i < (int)lines.size() && i < 2; i++) ui::text(6, 20 + i * 10, lines[i].c_str(), ui::FG);
        for (int i = 0; i < 4; i++) {
          int y = 42 + i * 19;
          bool s = i == sel;
          if (s) {
            ui::cv.fillRoundRect(3, y - 3, ui::W - 6, 17, 3, ui::ACC_BG);
            ui::cv.fillRect(3, y, 2, 11, ui::ACC);
          }
          ui::text(10, y + 2, String((char)('A' + i)) + "  " + d.qs[q].opt[i], s ? ui::ACC : ui::FG);
        }
        ui::footer("; . pick  Ent next  Esc back  Opt home");
        ui::flush();
        dirty = false;
      }
      ui::Key k;
      if (!ui::pollNav(k)) { delay(10); continue; }
      if (k.t == ui::Key::Up) { sel = (sel + 3) % 4; dirty = true; }
      else if (k.t == ui::Key::Down) { sel = (sel + 1) % 4; dirty = true; }
      else if (k.t == ui::Key::Char && k.c >= 'a' && k.c <= 'd') { sel = k.c - 'a'; dirty = true; }
      else if (k.t == ui::Key::Enter) { M.setAnswer(q, sel); ui::beep(ui::Beep::Select); q++; leave = true; }
      else if (ui::isBack(k)) {
        M.setAnswer(q, sel);  // keep what was picked
        if (k.t == ui::Key::Home || q == 0) return false;
        q--;
        leave = true;
      }
    }
  }
  return false;
}

// ---- scoring side effects ------------------------------------------------------------------------------------------------------------

struct Awarded {
  int gained = 0;
  uint32_t milestones = 0;
};

// The score of the current level changed (flag accepted, or the debrief was submitted). Updates points, levels and milestones.
Awarded recordScore(bool newCapture) {
  Awarded a;
  dk::Result r = M.score();
  a.gained = P.game.onScore(cur, r.total, r.rank, newCapture);
  if (newCapture) {
    a.milestones |= P.progress.onCaseClosed(r.total, r.rank, M.hintsUsed());
    if (P.game.allDone()) a.milestones |= P.progress.onAllLevelsDone();
  } else if (r.total > (int)P.progress.bestScore) {
    P.progress.bestScore = (uint32_t)r.total;
    P.progress.bestRank = r.rank;
  }
  progressSave();
  gameSave();
  saveMission();
  return a;
}

// ---- results ----------------------------------------------------------------------------------------------------------------------------

// Returns true if the player chose to start the debrief from here.
bool showResults() {
  ui::setScreen("mission-result");
  const dk::CaseData &d = M.data();
  dk::Result r = M.score();
  int pages = 1 + (M.closed() ? d.nqs : 0), page = 0;
  bool dirty = true;
  const bool canDebrief = d.nqs > 0 && M.captured() && !M.closed();
  uint32_t ver = rizzler::speechVersion();
  while (true) {
    uint32_t v = rizzler::speechVersion();
    if (v != ver) { ver = v; dirty = true; }
    if (dirty) {
      ui::cv.fillScreen(ui::BG);
      char hd[40];
      snprintf(hd, sizeof hd, "RESULT %d/%d", page + 1, pages);
      ui::header(hd, ui::Tag::Game);
      if (page == 0) {
        uint16_t rc = r.rank == 'S' || r.rank == 'A' ? ui::ACC : r.rank == 'B' ? ui::GAME : ui::WARN;
        ui::text(14, 22, String(r.rank), rc, 6);
        ui::text(70, 26, String(r.total) + "/100", ui::FG, 2);
        ui::text(70, 46, r.captured ? "Flag captured" : "Not captured yet", r.captured ? ui::ACC : ui::WARN);
        char b[40];
        int y = 66;
        snprintf(b, sizeof b, "Flag       %2d/%d", r.flagPts, d.flagPts);
        ui::text(10, y, b, ui::FG); y += 11;
        snprintf(b, sizeof b, "Objectives %2d/%d", r.objPts, d.objPts);
        ui::text(10, y, b, ui::FG); y += 11;
        snprintf(b, sizeof b, "Speed      %2d/%d", r.speedPts, d.speedPts);
        ui::text(10, y, b, ui::FG); y += 11;
        if (d.nqs > 0) {
          snprintf(b, sizeof b, "Debrief    %2d/%d", r.debriefPts, 4 * d.qPts);
          ui::text(10, y, b, M.closed() ? ui::FG : ui::DIM); y += 11;
        }
        snprintf(b, sizeof b, "Hints      -%d", r.hintPenalty);
        ui::text(10, y, b, r.hintPenalty ? ui::WARN : ui::DIM);
        rizzler::draw(ui::cv, 162, 26);
        if (rizzler::speaking()) ui::bubble(110, 94, 126, 2, rizzler::speech(), ui::GAME);
        ui::footer(canDebrief ? "Ent debrief  Esc later  Opt home" : pages > 1 ? "Ent answers  Esc done  Opt home" : "Esc done  Opt home");
      } else {
        int q = page - 1;
        ui::text(6, 20, String("Q") + (q + 1) + (r.right[q] ? "  RIGHT" : "  WRONG"), r.right[q] ? ui::ACC : ui::BAD);
        int y = 32;
        for (auto &l : dk::wrapText(d.qs[q].q, 38)) { ui::text(6, y, l.c_str(), ui::DIM); y += 10; }
        int a = M.answer(q);
        ui::text(6, y + 2, String("You: ") + (a >= 0 ? d.qs[q].opt[a] : "(no answer)"), r.right[q] ? ui::FG : ui::WARN);
        y += 14;
        if (!r.right[q]) { ui::text(6, y, String("Answer: ") + d.qs[q].opt[d.qs[q].correct], ui::ACC); y += 12; }
        for (auto &l : dk::wrapText(d.qs[q].why, 38)) { if (y > 108) break; ui::text(6, y, l.c_str(), ui::FG); y += 10; }
        ui::footer("< > page  Ent next  Esc done");
      }
      ui::flush();
      dirty = false;
    }
    if (page == 0 && rizzler::tick()) rizzler::blit(162, 26);
    ui::Key k;
    if (!ui::pollNav(k)) { delay(8); continue; }
    if (ui::isBack(k)) { ui::beep(ui::Beep::Back); return false; }
    if (k.t == ui::Key::Enter && page == 0 && canDebrief) return true;
    if ((k.t == ui::Key::Enter || k.t == ui::Key::Right) && page < pages - 1) { page++; dirty = true; }
    else if (k.t == ui::Key::Enter && page == pages - 1) return false;
    else if (k.t == ui::Key::Left && page > 0) { page--; dirty = true; }
  }
}

// ---- victory ----------------------------------------------------------------------------------------------------------------------------

// The "YAYYY!" screen. Everything is driven by elapsed time and polls the keyboard every frame, so it never blocks input.
// The sound (ui::jingle) and the RGB LED show (lights::celebrate) run from ui::service(), independent of this screen.
void victory(const dk::Result &r, const Awarded &aw, bool firstTime) {
  ui::setScreen("victory");
  ui::setDetail(String("level=") + cur + ",gained=" + aw.gained + ",total=" + r.total + ",rank=" + r.rank + ",first=" + (firstTime ? 1 : 0));
  rizzler::event(dk::PetEvent::Win);
  rizzler::say(dk::Say::FlagWin, true);
  ui::jingle();
  lights::celebrate();

  struct Bit { float x, y, vy, drift; uint8_t c; int8_t w, h; };
  static Bit bits[34];
  for (auto &b : bits) {
    b.x = (float)(random(0, ui::W));
    b.y = (float)(random(-ui::H, 0));
    b.vy = 28.0f + (float)random(0, 50);
    b.drift = (float)random(-12, 13);
    b.c = (uint8_t)random(0, 6);
    b.w = (int8_t)random(2, 5);
    b.h = (int8_t)random(2, 6);
  }
  static const uint16_t pal[6] = {ui::rgb(255, 96, 112), ui::rgb(255, 186, 84), ui::rgb(255, 238, 120), ui::ACC, ui::rgb(104, 168, 255), ui::GAME};
  const dk::CaseData &d = M.data();
  uint32_t t0 = millis(), last = t0;
  while (true) {
    uint32_t now = millis(), t = now - t0;
    float dt = (now - last) / 1000.0f;
    last = now;
    rizzler::tick();
    ui::cv.fillScreen(ui::BG);
    for (auto &b : bits) {
      b.y += b.vy * dt;
      b.x += b.drift * dt;
      if (b.y > ui::H) { b.y = -6; b.x = (float)random(0, ui::W); }
      ui::cv.fillRect((int)b.x, (int)b.y, b.w, b.h, pal[(b.c + t / 220) % 6]);
    }
    // title: six letters, each its own colour and its own bounce
    const char *title = "YAYYY!";
    for (int i = 0; i < 6; i++) {
      int bounce = (int)(fabsf(sinf((float)t / 140.0f + i * 0.7f)) * 7.0f);
      char ch[2] = {title[i], 0};
      ui::text(48 + i * 24, 6 - bounce + 7, ch, pal[(i + t / 130) % 6], 4);
    }
    rizzler::draw(ui::cv, 10, 50);
    // right side: what happened. A solid plate keeps the confetti from running through the text.
    ui::cv.fillRect(86, 48, ui::W - 86, ui::H - 48 - 14, ui::BG);
    ui::text(90, 52, String("LEVEL ") + (cur + 1) + " CLEARED", ui::ACC);
    ui::text(90, 63, d.title, ui::FG);
    int shown = aw.gained <= 0 ? 0 : (int)((uint32_t)aw.gained * min<uint32_t>(t, 1200) / 1200);
    if (aw.gained > 0) ui::text(90, 78, String("+") + shown + " pts", ui::WARN, 3);
    else ui::text(90, 80, firstTime ? "Flag captured" : "Again! No new points", ui::WARN);
    char rb[40];
    snprintf(rb, sizeof rb, "Score %d  Rank %c", r.total, r.rank);
    ui::text(90, 106, rb, ui::GAME);
    if (t > 700) ui::footer("Ent continue  Opt home");
    ui::flush();
    ui::Key k;
    if (ui::pollKey(k) && t > 700 && (k.t == ui::Key::Enter || ui::isBack(k))) break;
    delay(8);
  }
  rizzler::announceMilestones(aw.milestones);
}

// ---- terminal -----------------------------------------------------------------------------------------------------------------------------

void handleFlagOutcome(dk::FlagOutcome fo, bool &leaveTerminal) {
  switch (fo) {
    case dk::FlagOutcome::Accepted: {
      Awarded aw = recordScore(true);
      dk::Result r = M.score();
      victory(r, aw, P.game.lv[cur].wins <= 1);
      if (ui::homePending()) { leaveTerminal = true; return; }
      if (showResults()) {
        if (debriefFlow()) {
          M.close();
          Awarded a2 = recordScore(false);
          if (a2.gained > 0) ui::toast(String("Debrief bonus: +") + a2.gained + " pts", 8, 4000);
          rizzler::announceMilestones(a2.milestones);
          showResults();
        }
      }
      leaveTerminal = true;
      break;
    }
    case dk::FlagOutcome::Wrong:
      ui::beep(ui::Beep::Error);
      rizzler::say(dk::Say::FlagWrong, true);
      appendLine('>', std::string("Rizzler: ") + rizzler::speech().c_str());
      break;
    case dk::FlagOutcome::BadFormat: ui::beep(ui::Beep::Error); break;
    case dk::FlagOutcome::Repeat: ui::beep(ui::Beep::Ok); break;
    default: break;
  }
}

void terminal() {
  ui::setScreen("mission-terminal");
  if (logLines.empty()) {
    appendOutput(M.briefing());
    appendLine('#', "Type help. Tab completes names.");
  }
  String input;
  std::vector<String> history;
  int histPos = 0, scroll = 0;
  bool dirty = true, dirtyState = false;
  uint32_t last = millis(), lastSave = millis(), lastBlink = 0;
  bool blink = true;
  auto b = ui::body();
  const String title = upper(M.data().title);
  while (true) {
    uint32_t now = millis();
    uint32_t dt = now - last;
    last = now;
    M.addTime(dt > 1000 ? 1000 : dt);  // a stalled loop never counts as thinking time; the clock stops once the flag is in
    if (now - lastBlink > 500) { lastBlink = now; blink = !blink; dirty = true; }
    if (dirtyState && now - lastSave > 20000) { saveMission(); dirtyState = false; lastSave = now; }

    if (dirty) {
      b = ui::body();
      int inputY = ui::H - 12 - b.lh - 2;
      int rows = (inputY - 17) / b.lh;
      ui::cv.fillScreen(ui::BG);
      char right[24];
      if (M.captured()) snprintf(right, sizeof right, "FLAG %s", elapsedText(M).c_str());
      else snprintf(right, sizeof right, "%d/%d %s", M.clueCount(), M.clueTotal(), elapsedText(M).c_str());
      ui::header(title.c_str(), ui::Tag::Game, right, ui::ACC);
      ui::setDetail(String("level=") + cur + ",clues=" + M.clueCount() + ",hints=" + M.hintsUsed() + ",cmds=" + M.commandCount() + ",cwd=" + M.cwd().c_str() +
                    ",captured=" + (M.captured() ? 1 : 0) + ",wrong=" + M.wrongFlags() + ",closed=" + (M.closed() ? 1 : 0));
      int total = (int)logLines.size();
      scroll = constrain(scroll, 0, max(0, total - rows));
      int first = max(0, total - rows - scroll);
      for (int i = 0; i < rows && first + i < total; i++) ui::text(3, 18 + i * b.lh, logLines[first + i].text, tagColor(logLines[first + i].tag), b.scale);
      if (scroll > 0) ui::text(ui::W - 30, 18, "^more", ui::DIM);
      ui::cv.drawFastHLine(0, inputY - 2, ui::W, ui::LINE);
      String prompt = M.prompt().c_str();
      String shown = prompt + input;
      int maxCols = b.cols - 1;
      if ((int)shown.length() > maxCols) shown = shown.substring(shown.length() - maxCols);
      ui::text(3, inputY, shown + (blink ? "_" : " "), ui::FG, b.scale);
      ui::footer("Ent run  Tab fill  Esc back  Opt home");
      ui::flush();
      dirty = false;
    }

    ui::Key k;
    if (!ui::pollKey(k)) { delay(10); continue; }
    dirty = true;
    switch (k.t) {
      case ui::Key::Esc:
      case ui::Key::Home:
        M.takeAnnouncements();
        saveMission();
        ui::beep(ui::Beep::Back);
        return;
      case ui::Key::Back: if (input.length()) input.remove(input.length() - 1); break;
      case ui::Key::Up:  // history
        if (!history.empty() && histPos > 0) input = history[--histPos];
        break;
      case ui::Key::Down:
        if (histPos < (int)history.size() - 1) input = history[++histPos];
        else { histPos = history.size(); input = ""; }
        break;
      case ui::Key::Left: scroll += max(1, (ui::H - 12 - b.lh - 2 - 17) / b.lh - 1); break;
      case ui::Key::Right: scroll = max(0, scroll - max(1, (ui::H - 12 - b.lh - 2 - 17) / b.lh - 1)); break;
      case ui::Key::Tab: {
        std::vector<std::string> opts;
        std::string c = M.complete(input.c_str(), &opts);
        input = c.c_str();
        if (opts.size() > 1) {
          std::string joined;
          for (auto &o : opts) joined += (joined.empty() ? "" : "  ") + o;
          appendLine('#', joined);
        }
        break;
      }
      case ui::Key::Char:
        if (input.length() < 72) input += k.c;
        scroll = 0;
        break;
      case ui::Key::Enter: {
        scroll = 0;
        String cmd = input;
        cmd.trim();
        appendLine('c', (M.prompt() + input.c_str()));
        input = "";
        if (!cmd.length()) break;
        if (history.empty() || history.back() != cmd) history.push_back(cmd);
        if (history.size() > 20) history.erase(history.begin());
        histPos = history.size();
        if (cmd == "ask" || cmd == "oyster") {  // leave for the chat and come straight back: nothing here is lost
          saveMission();
          runChat();
          if (ui::homePending()) return;
          ui::setScreen("mission-terminal");
          appendLine('#', "Back in the level. Nothing was lost.");
          break;
        }
        int before = M.clueCount();
        bool isHint = cmd.startsWith("hint");
        dk::Lines out = M.run(cmd.c_str());
        if (M.takeClear()) logLines.clear();
        appendOutput(out);
        dirtyState = true;
        if (M.clueCount() > before) {
          ui::beep(ui::Beep::Ok);
          rizzler::event(dk::PetEvent::Discover);
          if (rizzler::say(dk::Say::Discover)) appendLine('>', std::string("Rizzler: ") + rizzler::speech().c_str());
          if (M.clueCount() == M.clueTotal() && !M.captured()) appendLine('>', "Rizzler: all objectives done. The flag next!");
          saveMission();
          dirtyState = false;
        } else if (!out.empty() && out[0][0] == '!') {
          ui::beep(ui::Beep::Error);
        }
        M.takeAnnouncements();
        if (isHint && !out.empty() && out[0][0] == '>') {
          rizzler::event(dk::PetEvent::HelpOpened);
          String h;
          for (size_t i = 1; i < out.size(); i++) h += String(out[i].c_str() + 1) + " ";
          if (h.length()) ui::toast(h, 4, 7000);
          saveMission();
        }
        dk::FlagOutcome fo = M.takeFlagOutcome();
        if (fo != dk::FlagOutcome::None) {
          bool leave = false;
          handleFlagOutcome(fo, leave);
          if (leave || ui::homePending()) return;
          ui::setScreen("mission-terminal");
        }
        if (M.takeSubmitRequest()) {
          saveMission();
          if (debriefFlow()) {
            M.close();
            Awarded a2 = recordScore(false);
            if (a2.gained > 0) ui::toast(String("Debrief bonus: +") + a2.gained + " pts", 8, 4000);
            rizzler::announceMilestones(a2.milestones);
            showResults();
            return;
          }
          if (ui::homePending()) return;
          ui::setScreen("mission-terminal");
          appendLine('#', "Back in the terminal. Answers are kept.");
        }
        break;
      }
      default: break;
    }
  }
}

// ---- menus ------------------------------------------------------------------------------------------------------------------------------

String levelDetail(int i, uint16_t &c) {
  const dk::LevelRec &r = P.game.lv[i];
  if (!P.game.unlocked(i)) { c = ui::DIM; return "locked"; }
  if (r.done) { c = ui::ACC; return String(r.rank) + " " + r.best; }
  dk::Mission m(dk::level(i));
  String s = missionLoad(i);
  if (s.length() && m.restore(s.c_str()) && started(m)) { c = ui::WARN; return String(m.clueCount()) + "/" + m.clueTotal() + " " + elapsedText(m); }
  c = ui::GAME;
  return "new";
}

void levelMenu(int i) {
  int sel = 0;
  while (true) {
    ui::setScreen("level");
    if (ui::homePending()) return;
    loadLevel(i);
    const dk::CaseData &d = M.data();
    bool began = started(M), done = P.game.lv[i].done, canDebrief = d.nqs > 0 && M.captured() && !M.closed();
    const char *items[4];
    int n = 0, actPlay = -1, actBrief = -1, actDebrief = -1, actRestart = -1;
    items[n] = done && !began ? "Play again" : done ? "Review result" : began ? "Continue" : "Start";
    actPlay = n++;
    items[n] = "Briefing";
    actBrief = n++;
    if (canDebrief) { items[n] = "Debrief (bonus)"; actDebrief = n++; }
    if (began || done) { items[n] = "Restart level"; actRestart = n++; }
    static String d0;
    if (done) d0 = String("best ") + P.game.lv[i].rank + " " + P.game.lv[i].best;
    else if (began) d0 = String(M.clueCount()) + "/" + M.clueTotal() + " obj " + elapsedText(M);
    else d0 = d.minutes;
    char title[40];
    snprintf(title, sizeof title, "LEVEL %d %s", i + 1, upper(d.title).c_str());
    int r = ui::menu(
        title, items, n, sel, ui::Tag::Game,
        [](int idx, uint16_t &c) -> String {
          c = ui::DIM;
          return idx == 0 ? d0 : String("");
        });
    if (r < 0) return;
    sel = r;
    if (r == actPlay) {
      if (M.captured() && began) {
        if (showResults() && debriefFlow()) {
          M.close();
          recordScore(false);
          showResults();
        }
      } else {
        if (!began) {
          ui::message("BRIEFING", String(d.briefing), ui::FG, ui::Tag::Game);
          if (ui::homePending()) return;
        }
        if (!P.nvsOk) ui::message("Heads up", "Progress cannot be saved on this device right now. You can still play; it will not be remembered after you leave.", ui::WARN);
        terminal();
        if (ui::homePending()) return;
      }
    } else if (r == actBrief) {
      ui::message("BRIEFING", String(d.briefing), ui::FG, ui::Tag::Game);
    } else if (r == actDebrief) {
      if (debriefFlow()) {
        M.close();
        Awarded a = recordScore(false);
        if (a.gained > 0) ui::toast(String("Debrief bonus: +") + a.gained + " pts", 8, 4000);
        rizzler::announceMilestones(a.milestones);
        showResults();
      }
    } else if (r == actRestart) {
      if (ui::confirm("Restart level?", "This clears your progress on this level. Points, rank and unlocks you already earned stay.")) {
        M.reset();
        logLines.clear();
        missionClear(i);
        sel = 0;
      }
    }
  }
}

}  // namespace

// Used by Ask Oyster: one progressive hint for the level the player is on (costs points exactly like typing `hint` in the terminal).
String missionChatHint() {
  int lvl = -1;
  if (loadedAny && !M.captured()) lvl = cur;
  for (int i = 0; lvl < 0 && i < dk::kLevelCount; i++)
    if (P.game.unlocked(i) && !P.game.lv[i].done) lvl = i;
  if (lvl < 0) return "You have captured every flag. Nothing left to hint.";
  loadLevel(lvl);
  dk::Lines out = M.run("hint");
  saveMission();
  String s = String("Level ") + (lvl + 1) + " ";
  for (auto &l : out)
    if (!l.empty()) s += String(l.c_str() + 1) + " ";
  s.trim();
  return s;
}

void runMissions() {
  int sel = 0;
  while (true) {
    ui::setScreen("missions");
    if (ui::homePending()) return;
    const char *items[dk::kLevelCount];
    static String labels[dk::kLevelCount];
    for (int i = 0; i < dk::kLevelCount; i++) {
      labels[i] = dk::level(i).title;
      items[i] = labels[i].c_str();
    }
    char title[40];
    snprintf(title, sizeof title, "MISSIONS  %u pts", (unsigned)P.game.points);
    ui::setDetail(String("points=") + P.game.points + ",done=" + P.game.levelsDone() + ",unlocked=" + (P.game.unlocked(1) ? 1 : 0) + (P.game.unlocked(2) ? 1 : 0));
    int r = ui::menu(
        title, items, dk::kLevelCount, sel, ui::Tag::Game, [](int i, uint16_t &c) -> String { return levelDetail(i, c); });
    if (r < 0) return;
    sel = r;
    if (!P.game.unlocked(r)) {
      ui::beep(ui::Beep::Error);
      ui::message("LOCKED", String("Capture the flag in level ") + r + ": " + dk::level(r - 1).title + " to unlock this one.", ui::WARN, ui::Tag::Game);
      continue;
    }
    levelMenu(r);
    if (ui::homePending()) return;
  }
}
