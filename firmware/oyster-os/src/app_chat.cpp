// Ask Oyster: typed questions answered ON THE DECK. There is no network path at all in this firmware.
//   * Questions about the game or cyber basics get a short answer from a fixed table (help_logic), always labelled "not AI".
//   * Game hints ("hint", "I'm stuck") come from the level's own progressive hint ladder and cost points like `hint` does.
// Opening and leaving the chat never changes the mission state.
#include <vector>

#include "app.h"
#include "help_logic.h"
#include "prefs.h"
#include "rizzler.h"
#include "textutil.h"

namespace {

enum Kind : uint8_t { K_USER, K_LOCAL, K_HINT };

struct Entry {
  Kind kind;
  std::string text;
};

std::vector<Entry> log_;  // in memory only: gone at power off

struct Row {
  std::string s;
  uint16_t color;
};

void buildRows(std::vector<Row> &rows) {
  while (log_.size() > 40) log_.erase(log_.begin());
  rows.clear();
  int cols = ui::body().cols - 1;
  auto block = [&](const std::string &t, uint16_t c) {
    for (auto &l : dk::wrapText(t, cols)) rows.push_back({l, c});
  };
  if (log_.empty()) {
    block("Ask about the game or cyber basics, then press Enter.", ui::DIM);
    block("Say 'topics' for the list, 'hint' for a hint on your level.", ui::DIM);
    block("Works with no Wi-Fi, data or laptop.", ui::DIM);
  }
  for (auto &e : log_) {
    if (e.kind == K_USER) {
      block("> " + e.text, ui::ACC);
      continue;
    }
    rows.push_back({e.kind == K_HINT ? "Game hint (from the level):" : "Oyster (offline, not AI):", e.kind == K_HINT ? ui::GAME : ui::WARN});
    block(e.text, ui::FG);
    rows.push_back({"", ui::FG});
  }
}

int bodyRows() {
  auto b = ui::body();
  return (ui::H - 12 - b.lh - 3 - 15) / b.lh;
}

void draw(const std::vector<Row> &rows, int scroll, const String &input) {
  auto b = ui::body();
  int n = bodyRows();
  ui::cv.fillScreen(ui::BG);
  ui::header("ASK OYSTER", ui::Tag::None, "OFFLINE", ui::ACC);
  for (int i = 0; i < n; i++) {
    int idx = scroll + i;
    if (idx >= (int)rows.size()) break;
    ui::text(3, 17 + i * b.lh, rows[idx].s.c_str(), rows[idx].color, b.scale);
  }
  if (scroll + n < (int)rows.size()) ui::text(ui::W - 10, 17 + (n - 1) * b.lh, "v", ui::DIM);
  int inputY = ui::H - 12 - b.lh - 1;
  ui::cv.drawFastHLine(0, inputY - 2, ui::W, ui::LINE);
  String shown = input;
  int maxc = b.cols - 3;
  if ((int)shown.length() > maxc) shown = shown.substring(shown.length() - maxc);
  ui::text(3, inputY, String("> ") + shown + "_", ui::FG, b.scale);
  ui::footer("Ent ask  ; . scroll  Esc back");
  ui::flush();
}

}  // namespace

void runChat() {
  ui::setScreen("chat");
  rizzler::say(dk::Say::OysterOpen, true);
  String input;
  std::vector<Row> rows;
  buildRows(rows);
  int scroll = 0;
  bool dirty = true;
  while (true) {
    if (ui::homePending()) return;
    if (dirty) {
      ui::setDetail(String("status=OFFLINE,turns=") + (int)log_.size());
      draw(rows, scroll, input);
      dirty = false;
    }
    ui::Key k;
    if (!ui::pollNav(k)) { delay(10); continue; }
    int maxScroll = max(0, (int)rows.size() - bodyRows());
    switch (k.t) {
      case ui::Key::Home: return;
      case ui::Key::Esc:
        if (input.length()) { input = ""; dirty = true; break; }
        ui::beep(ui::Beep::Back);
        return;
      case ui::Key::Up: scroll = constrain(scroll - 1, 0, maxScroll); dirty = true; break;
      case ui::Key::Down: scroll = constrain(scroll + 1, 0, maxScroll); dirty = true; break;
      case ui::Key::Left: scroll = constrain(scroll - bodyRows(), 0, maxScroll); dirty = true; break;
      case ui::Key::Right: scroll = constrain(scroll + bodyRows(), 0, maxScroll); dirty = true; break;
      case ui::Key::Back:
        if (input.length()) { input.remove(input.length() - 1); dirty = true; }
        break;
      case ui::Key::Tab:
        if (ui::confirm("Clear chat?", "Forget this conversation. Your mission and points are not affected.")) {
          log_.clear();
          buildRows(rows);
          scroll = 0;
        }
        dirty = true;
        break;
      case ui::Key::Char:
        if (input.length() < 300) input += k.c;
        dirty = true;
        break;
      case ui::Key::Enter: {
        String qs = input;
        qs.trim();
        if (!qs.length()) break;
        std::string q = qs.c_str();
        input = "";
        uint32_t ms = P.progress.onOysterAsked();
        if (ms) { progressSave(); rizzler::announceMilestones(ms); }
        log_.push_back({K_USER, q});
        if (dk::wantsGameHint(q)) {
          log_.push_back({K_HINT, missionChatHint().c_str()});
          rizzler::event(dk::PetEvent::HelpOpened);
        } else {
          log_.push_back({K_LOCAL, dk::localHelp(q).text});
        }
        buildRows(rows);
        scroll = max(0, (int)rows.size() - bodyRows());
        dirty = true;
        break;
      }
      default: break;
    }
  }
}
