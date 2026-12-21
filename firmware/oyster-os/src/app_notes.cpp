// Notes and security checklists. Saved on the microSD card when one is present, otherwise on internal flash.
#include <FS.h>

#include <algorithm>
#include <vector>

#include "app.h"
#include "notes_logic.h"
#include "prefs.h"
#include "rizzler.h"
#include "storage.h"
#include "textutil.h"

namespace {

const char *DIR_PATH = "/deck/notes";
constexpr size_t kMaxNotes = 99;

struct Entry {
  dk::NoteKind kind;
  uint32_t id;
  String name, title, sub;
};

String pathOf(const String &name) { return String(DIR_PATH) + "/" + name; }

bool listEntries(FS &fs, std::vector<Entry> &out) {
  out.clear();
  if (!storage::ensureDir(fs, DIR_PATH)) return false;
  File root = fs.open(DIR_PATH);
  if (!root || !root.isDirectory()) return false;
  for (File f = root.openNextFile(); f; f = root.openNextFile()) {
    if (f.isDirectory()) continue;
    String n = f.name();
    int s = n.lastIndexOf('/');
    if (s >= 0) n = n.substring(s + 1);
    dk::NoteKind k;
    uint32_t id;
    if (!dk::parseNoteFileName(n.c_str(), k, id)) continue;  // skips temp files and anything else
    Entry e{k, id, n, "", ""};
    String body;
    storage::readFile(fs, pathOf(n), body, 600);
    if (k == dk::NoteKind::Text) {
      e.title = dk::noteTitle(dk::sanitizeAscii(body.c_str()), 22).c_str();
      e.sub = "note";
    } else {
      dk::Checklist c = dk::Checklist::parse(dk::sanitizeAscii(body.c_str()));
      e.title = c.title.c_str();
      e.sub = "";
    }
    out.push_back(e);
    if (out.size() >= kMaxNotes) break;
  }
  std::sort(out.begin(), out.end(), [](const Entry &a, const Entry &b) { return a.id > b.id; });
  return true;
}

uint32_t nextId(const std::vector<Entry> &v) {
  uint32_t mx = 0;
  for (auto &e : v) mx = std::max(mx, e.id);
  return mx + 1;
}

void noteSavedCelebration(bool isNew) {
  if (!isNew) return;
  uint32_t fresh = P.progress.onNoteSaved();
  progressSave();
  rizzler::event(dk::PetEvent::NoteSaved);
  rizzler::say(dk::Say::NoteSaved);
  ui::beep(ui::Beep::Ok);
  if (fresh) rizzler::announceMilestones(fresh);
}

// Returns true if the text was written (or there was nothing to write).
bool saveText(FS &fs, const String &name, const String &text, String &err) {
  return storage::writeFile(fs, pathOf(name), text, err);
}

// ---- editor -----------------------------------------------------------------------------------------------------------------------

// Edits `text` in place. Returns true if the user kept changes (and they were saved by `save`).
// save() is called with the final text; it returns false with an error message if the write failed.
template <typename SaveFn>
bool editor(const char *title, dk::Editor &ed, SaveFn save) {
  ui::setScreen("notes-edit");
  bool dirty = true;
  uint32_t lastBlink = 0;
  bool blink = true;
  int top = 0;
  while (true) {
    auto b = ui::body();
    int rows = ui::bodyRows(18, ui::H - 14);
    if (millis() - lastBlink > 500) { lastBlink = millis(); blink = !blink; dirty = true; }
    if (dirty) {
      auto L = dk::layoutText(ed.text(), b.cols);
      size_t r, c;
      ed.rowCol(b.cols, r, c);
      if ((int)r < top) top = r;
      if ((int)r >= top + rows) top = r - rows + 1;
      ui::cv.fillScreen(ui::BG);
      char right[16];
      snprintf(right, sizeof right, "%u/%u", (unsigned)ed.text().size(), (unsigned)ed.maxLen());
      ui::header(title, ui::Tag::None, right, ed.text().size() > ed.maxLen() - 100 ? ui::WARN : ui::DIM);
      for (int i = 0; i < rows && top + i < (int)L.size(); i++) {
        const dk::VLine &v = L[top + i];
        ui::text(3, 19 + i * b.lh, ed.text().substr(v.start, v.end - v.start).c_str(), ui::FG, b.scale);
      }
      if (blink) {
        int cy = 19 + ((int)r - top) * b.lh;
        ui::cv.fillRect(3 + (int)c * 6 * b.scale, cy + 8 * b.scale - 1, 6 * b.scale - 1, 2, ui::ACC);
      }
      ui::footer("Esc save  Fn+arrows move  Del erase");
      ui::flush();
      dirty = false;
    }
    ui::Key k;
    if (!ui::pollKey(k)) { delay(10); continue; }
    dirty = true;
    blink = true;
    switch (k.t) {
      case ui::Key::Char: if (!ed.insert(k.c)) ui::beep(ui::Beep::Error); break;
      case ui::Key::Enter: ed.newline(); break;
      case ui::Key::Back: ed.backspace(); break;
      case ui::Key::Up: ed.up(b.cols); break;
      case ui::Key::Down: ed.down(b.cols); break;
      case ui::Key::Left: ed.left(); break;
      case ui::Key::Right: ed.right(); break;
      case ui::Key::Tab: ed.insert(' '); ed.insert(' '); break;
      case ui::Key::Home:
      case ui::Key::Esc: {
        if (!ed.dirty()) return false;
        bool home = k.t == ui::Key::Home;
        int choice = 0;  // Home: never lose text, save it
        if (!home) {
          static const char *const O[3] = {"Save and close", "Discard changes", "Keep editing"};
          choice = ui::menu("LEAVE EDITOR", O, 3, 0, ui::Tag::None, nullptr, "; . pick  Ent select  Esc keep editing");
          if (choice < 0) choice = 2;
        }
        if (choice == 2) { ui::setScreen("notes-edit"); break; }
        if (choice == 1) return false;
        while (true) {
          String err;
          if (save(err)) return true;
          ui::beep(ui::Beep::Error);
          if (home || !ui::confirm("Could not save", err + ". Your text is still here.", "Ent retry  Esc keep editing")) break;
        }
        if (home) return false;
        ui::setScreen("notes-edit");
        break;
      }
      default: break;
    }
  }
}

// ---- text note ------------------------------------------------------------------------------------------------------------------------

void newNote(FS &fs, const std::vector<Entry> &all) {
  if (all.size() >= kMaxNotes) {
    ui::message("Notes full", "You have 99 notes. Delete one to make room.", ui::WARN);
    return;
  }
  dk::Editor ed(2000);
  uint32_t id = nextId(all);
  bool saved = editor("NEW NOTE", ed, [&](String &err) {
    if (dk::trim(ed.text()).empty()) return true;  // nothing to save
    return saveText(fs, dk::noteFileName(dk::NoteKind::Text, id).c_str(), ed.text().c_str(), err);
  });
  if (saved && !dk::trim(ed.text()).empty()) {
    noteSavedCelebration(true);
    ui::toast("Note saved.", 8, 2500);
  }
}

void viewNote(FS &fs, const Entry &e) {
  while (true) {
    ui::setScreen("notes-view");
    if (ui::homePending()) return;
    String body;
    if (!storage::readFile(fs, pathOf(e.name), body, 4096)) {
      ui::message("Cannot read note", "The file could not be read. The card may have been removed.", ui::WARN);
      return;
    }
    auto b = ui::body();
    auto lines = dk::wrapText(dk::sanitizeAscii(body.c_str()), b.cols);
    int rows = ui::bodyRows(18, ui::H - 14), top = 0;
    bool dirty = true, edit = false;
    while (!edit) {
      if (dirty) {
        ui::cv.fillScreen(ui::BG);
        ui::header(e.title.c_str());
        for (int i = 0; i < rows && top + i < (int)lines.size(); i++) ui::text(3, 19 + i * b.lh, lines[top + i].c_str(), ui::FG, b.scale);
        ui::footer("; . scroll  E edit  D delete  Esc back");
        ui::flush();
        dirty = false;
      }
      ui::Key k;
      if (!ui::pollNav(k)) { delay(10); continue; }
      if (ui::isBack(k)) return;
      if (k.t == ui::Key::Up && top > 0) { top--; dirty = true; }
      else if (k.t == ui::Key::Down && top + rows < (int)lines.size()) { top++; dirty = true; }
      else if (k.t == ui::Key::Char && (k.c == 'e' || k.c == 'E')) edit = true;
      else if ((k.t == ui::Key::Char && (k.c == 'd' || k.c == 'D')) || k.t == ui::Key::Back) {
        if (ui::confirm("Delete note?", "\"" + e.title + "\" will be deleted. This cannot be undone.", "Ent delete  Esc keep")) {
          if (!fs.remove(pathOf(e.name))) ui::message("Delete failed", "The note could not be deleted.", ui::BAD);
          return;
        }
        dirty = true;
      }
    }
    dk::Editor ed(2000);
    ed.load(dk::sanitizeAscii(body.c_str()));
    editor("EDIT NOTE", ed, [&](String &err) { return saveText(fs, e.name, ed.text().c_str(), err); });
    if (ui::homePending()) return;
  }
}

// ---- checklist -------------------------------------------------------------------------------------------------------------------------

bool saveChecklist(FS &fs, const String &name, const dk::Checklist &c, String &err) {
  return storage::writeFile(fs, pathOf(name), c.serialize().c_str(), err);
}

void viewChecklist(FS &fs, const Entry &e) {
  ui::setScreen("checklist");
  String body;
  if (!storage::readFile(fs, pathOf(e.name), body, 2048)) {
    ui::message("Cannot read list", "The file could not be read. The card may have been removed.", ui::WARN);
    return;
  }
  dk::Checklist c = dk::Checklist::parse(dk::sanitizeAscii(body.c_str()));
  int sel = 0, top = 0;
  const int rows = 8;
  bool dirty = true;
  auto persist = [&]() {
    String err;
    if (!saveChecklist(fs, e.name, c, err)) {
      ui::beep(ui::Beep::Error);
      ui::toast(String("Not saved: ") + err, 4, 4000);
      return false;
    }
    return true;
  };
  while (true) {
    if (ui::homePending()) return;
    if (dirty) {
      ui::cv.fillScreen(ui::BG);
      char right[12];
      snprintf(right, sizeof right, "%d/%d", c.doneCount(), (int)c.items.size());
      ui::header(c.title.c_str(), ui::Tag::None, right, c.doneCount() == (int)c.items.size() && !c.items.empty() ? ui::ACC : ui::DIM);
      if (c.items.empty()) ui::text(8, 40, "Empty list. Press A to add an item.", ui::DIM);
      if (sel < top) top = sel;
      if (sel >= top + rows) top = sel - rows + 1;
      for (int i = 0; i < rows && top + i < (int)c.items.size(); i++) {
        int y = 18 + i * 13;
        const dk::CheckItem &it = c.items[top + i];
        bool s = top + i == sel;
        if (s) ui::cv.fillRoundRect(2, y - 2, ui::W - 4, 13, 2, ui::ACC_BG);
        ui::cv.drawRect(8, y, 8, 8, it.done ? ui::ACC : ui::DIM);
        if (it.done) ui::cv.fillRect(10, y + 2, 4, 4, ui::ACC);
        ui::text(22, y, it.text.c_str(), it.done ? ui::DIM : (s ? ui::ACC : ui::FG));
      }
      ui::footer("Ent tick  A add  X del  Esc back");
      ui::flush();
      dirty = false;
    }
    ui::Key k;
    if (!ui::pollNav(k)) { delay(10); continue; }
    if (ui::isBack(k)) return;
    if (k.t == ui::Key::Up && sel > 0) { sel--; dirty = true; }
    else if (k.t == ui::Key::Down && sel + 1 < (int)c.items.size()) { sel++; dirty = true; }
    else if (k.t == ui::Key::Enter && !c.items.empty()) {
      c.items[sel].done = !c.items[sel].done;
      persist();
      ui::beep(c.items[sel].done ? ui::Beep::Select : ui::Beep::Back);
      if (c.items[sel].done && c.doneCount() == (int)c.items.size()) {
        rizzler::event(dk::PetEvent::Celebrate);
        ui::toast("Checklist complete. Nicely done.", 8, 3500);
      }
      dirty = true;
    } else if (k.t == ui::Key::Char && (k.c == 'a' || k.c == 'A')) {
      if (c.items.size() >= dk::Checklist::kMaxItems) {
        ui::toast("List is full (16 items).", 4, 2500);
      } else {
        String t;
        if (ui::textInput("ADD ITEM", "New item:", t, dk::Checklist::kMaxItemLen)) {
          t.trim();
          if (t.length()) { c.items.push_back({false, t.c_str()}); sel = c.items.size() - 1; persist(); }
        }
        ui::setScreen("checklist");
      }
      dirty = true;
    } else if (((k.t == ui::Key::Char && (k.c == 'x' || k.c == 'X')) || k.t == ui::Key::Back) && !c.items.empty()) {
      if (ui::confirm("Remove item?", String("\"") + c.items[sel].text.c_str() + "\"", "Ent remove  Esc keep")) {
        c.items.erase(c.items.begin() + sel);
        sel = std::min(sel, std::max(0, (int)c.items.size() - 1));
        persist();
      }
      ui::setScreen("checklist");
      dirty = true;
    } else if (k.t == ui::Key::Char && (k.c == 'd' || k.c == 'D')) {
      if (ui::confirm("Delete list?", String("\"") + c.title.c_str() + "\" will be deleted. This cannot be undone.", "Ent delete  Esc keep")) {
        if (!fs.remove(pathOf(e.name))) ui::message("Delete failed", "The list could not be deleted.", ui::BAD);
        return;
      }
      ui::setScreen("checklist");
      dirty = true;
    }
  }
}

void newChecklist(FS &fs, const std::vector<Entry> &all) {
  if (all.size() >= kMaxNotes) {
    ui::message("Notes full", "You have 99 notes. Delete one to make room.", ui::WARN);
    return;
  }
  std::vector<const char *> names;
  names.push_back("Blank checklist");
  for (int i = 0; i < dk::checklistTemplateCount(); i++) names.push_back(dk::checklistTemplateName(i));
  int pick = ui::menu("NEW CHECKLIST", names.data(), (int)names.size(), 1);
  if (pick < 0) return;
  dk::Checklist c;
  if (pick == 0) {
    String t;
    if (!ui::textInput("LIST NAME", "Name your checklist:", t, dk::Checklist::kMaxTitleLen)) return;
    t.trim();
    c.title = t.length() ? t.c_str() : "My checklist";
  } else {
    c = dk::checklistTemplate(pick - 1);
  }
  Entry e{dk::NoteKind::Checklist, nextId(all), "", c.title.c_str(), ""};
  e.name = dk::noteFileName(dk::NoteKind::Checklist, e.id).c_str();
  String err;
  if (!saveChecklist(fs, e.name, c, err)) {
    ui::message("Could not save", err + ". Check the card or storage in Tools > Device info.", ui::BAD);
    return;
  }
  noteSavedCelebration(true);
  viewChecklist(fs, e);
}

}  // namespace

void runNotes() {
  int sel = 0;
  while (true) {
    ui::setScreen("notes");
    if (ui::homePending()) return;
    FS *fs = storage::notesFs();
    if (!fs) {
      ui::message("Notes need storage", String("Neither a microSD card nor the internal flash storage is available right now.\n\nInternal flash: ") + storage::flashStatus() +
                                            "\n\nInsert a card, or reset storage in Settings > Storage.",
                  ui::WARN);
      return;
    }
    std::vector<Entry> all;
    if (!listEntries(*fs, all)) {
      ui::message("Notes unavailable", String("Could not open the notes folder on ") + storage::notesLabel() + ". If this is a card, check it is seated and not locked.", ui::WARN);
      return;
    }
    ui::setDetail(String("notes=") + (int)all.size() + ",store=" + storage::notesLabel());
    static std::vector<String> labels, details;
    labels.clear();
    details.clear();
    labels.push_back("+ New note");
    details.push_back(storage::notesLabel());
    labels.push_back("+ New checklist");
    details.push_back("");
    for (auto &e : all) {
      labels.push_back(e.title);
      String sub = e.sub;
      if (e.kind == dk::NoteKind::Checklist) {
        String body;
        if (storage::readFile(*fs, pathOf(e.name), body, 2048)) {
          dk::Checklist c = dk::Checklist::parse(dk::sanitizeAscii(body.c_str()));
          sub = String(c.doneCount()) + "/" + String((int)c.items.size());
        }
      }
      details.push_back(sub);
    }
    std::vector<const char *> ptrs;
    for (auto &l : labels) ptrs.push_back(l.c_str());
    sel = ui::menu("NOTES", ptrs.data(), (int)ptrs.size(), sel, ui::Tag::None, [](int i, uint16_t &c) -> String {
      c = ui::DIM;
      return i < (int)details.size() ? details[i] : String("");
    });
    if (sel < 0) return;
    if (sel == 0) newNote(*fs, all);
    else if (sel == 1) newChecklist(*fs, all);
    else if (all[sel - 2].kind == dk::NoteKind::Text) viewNote(*fs, all[sel - 2]);
    else viewChecklist(*fs, all[sel - 2]);
  }
}
