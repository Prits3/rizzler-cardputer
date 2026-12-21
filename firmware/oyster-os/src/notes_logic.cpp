#include "notes_logic.h"

#include <cstdio>
#include <cstdlib>

#include "textutil.h"

namespace dk {

std::vector<VLine> layoutText(const std::string &t, size_t cols) {
  std::vector<VLine> out;
  if (cols == 0) cols = 1;
  size_t pos = 0;
  while (true) {
    size_t nl = t.find('\n', pos);
    size_t lineEnd = nl == std::string::npos ? t.size() : nl;
    size_t s = pos;
    while (true) {
      size_t remain = lineEnd - s;
      if (remain <= cols) {
        out.push_back({s, lineEnd, lineEnd + 1});
        break;
      }
      size_t lim = s + cols, end, next;
      if (t[lim] == ' ') {
        end = lim;
        next = lim + 1;
      } else {
        size_t sp = t.rfind(' ', lim - 1);
        if (sp != std::string::npos && sp >= s && sp > s) {
          end = sp;
          next = sp + 1;
        } else {
          end = next = lim;
        }
      }
      out.push_back({s, end, next});
      s = next;
    }
    if (nl == std::string::npos) break;
    pos = nl + 1;
  }
  return out;
}

void Editor::load(const std::string &s) {
  t_.clear();
  for (char c : s)
    if ((c >= 0x20 && c < 0x7f) || c == '\n') t_ += c;
  if (t_.size() > max_) t_.resize(max_);
  cur_ = t_.size();
  dirty_ = false;
}

bool Editor::insert(char c) {
  if (!((c >= 0x20 && c < 0x7f) || c == '\n')) return false;
  if (t_.size() >= max_) return false;
  t_.insert(t_.begin() + cur_, c);
  cur_++;
  dirty_ = true;
  return true;
}

void Editor::backspace() {
  if (cur_ == 0) return;
  t_.erase(cur_ - 1, 1);
  cur_--;
  dirty_ = true;
}

void Editor::del() {
  if (cur_ >= t_.size()) return;
  t_.erase(cur_, 1);
  dirty_ = true;
}

static size_t lineOf(const std::vector<VLine> &L, size_t c) {
  for (size_t i = 0; i < L.size(); i++)
    if (c >= L[i].start && c < L[i].next) return i;
  return L.size() - 1;
}

void Editor::rowCol(size_t cols, size_t &row, size_t &col) const {
  auto L = layoutText(t_, cols);
  row = lineOf(L, cur_);
  col = cur_ - L[row].start;
}

void Editor::moveRows(int d, size_t cols) {
  auto L = layoutText(t_, cols);
  size_t r = lineOf(L, cur_), col = cur_ - L[r].start;
  if ((d < 0 && r == 0) || (d > 0 && r + 1 >= L.size())) return;
  size_t nr = d < 0 ? r - 1 : r + 1;
  size_t len = L[nr].end - L[nr].start;
  cur_ = L[nr].start + (col < len ? col : len);
}

void Editor::home(size_t cols) {
  auto L = layoutText(t_, cols);
  cur_ = L[lineOf(L, cur_)].start;
}

void Editor::end(size_t cols) {
  auto L = layoutText(t_, cols);
  cur_ = L[lineOf(L, cur_)].end;
}

// ---- files ------------------------------------------------------------------------------------------------------------

std::string noteFileName(NoteKind k, uint32_t id) {
  char b[24];
  std::snprintf(b, sizeof b, k == NoteKind::Text ? "n%04u.txt" : "c%04u.chk", (unsigned)(id % 10000));
  return b;
}

bool parseNoteFileName(const std::string &name, NoteKind &k, uint32_t &id) {
  if (name.size() != 9) return false;
  if (name[0] == 'n' && name.compare(5, 4, ".txt") == 0) k = NoteKind::Text;
  else if (name[0] == 'c' && name.compare(5, 4, ".chk") == 0) k = NoteKind::Checklist;
  else return false;
  uint32_t v = 0;
  for (int i = 1; i <= 4; i++) {
    if (name[i] < '0' || name[i] > '9') return false;
    v = v * 10 + (uint32_t)(name[i] - '0');
  }
  id = v;
  return true;
}

std::string noteTitle(const std::string &text, size_t maxLen) {
  size_t pos = 0;
  while (pos <= text.size()) {
    size_t nl = text.find('\n', pos);
    std::string line = trim(text.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos));
    if (!line.empty()) return clip(line, maxLen);
    if (nl == std::string::npos) break;
    pos = nl + 1;
  }
  return "(empty note)";
}

// ---- checklists -------------------------------------------------------------------------------------------------------

int Checklist::doneCount() const {
  int n = 0;
  for (auto &i : items) n += i.done;
  return n;
}

std::string Checklist::serialize() const {
  std::string o = "# " + title + "\n";
  for (auto &i : items) o += (i.done ? "[x] " : "[ ] ") + i.text + "\n";
  return o;
}

Checklist Checklist::parse(const std::string &s) {
  Checklist c;
  size_t pos = 0;
  while (pos <= s.size()) {
    size_t nl = s.find('\n', pos);
    std::string line = s.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.rfind("# ", 0) == 0 && c.title.empty()) c.title = clip(sanitizeAscii(line.substr(2)), kMaxTitleLen);
    else if (line.size() >= 4 && line[0] == '[' && (line[1] == ' ' || line[1] == 'x') && line[2] == ']' && line[3] == ' ') {
      std::string t = clip(trim(sanitizeAscii(line.substr(4))), kMaxItemLen);
      if (!t.empty() && c.items.size() < kMaxItems) c.items.push_back({line[1] == 'x', t});
    }
    if (nl == std::string::npos) break;
    pos = nl + 1;
  }
  if (c.title.empty()) c.title = "Checklist";
  return c;
}

struct Template {
  const char *name;
  const char *items[8];
};
static const Template TEMPLATES[] = {
    {"Phishing: what to do",
     {"Do not click or reply", "Screenshot the message", "Report it to IT or the provider", "Delete it from inbox and trash",
      "If you clicked: change that password", "Turn on 2-step login", "Check recent sign-ins", nullptr}},
    {"New phone or laptop",
     {"Install all system updates", "Set a strong screen lock", "Turn on disk encryption", "Enable find-my-device", "Set up a password manager",
      "Turn on automatic updates", "Make a first backup", nullptr}},
    {"Public Wi-Fi",
     {"Confirm the network name with staff", "Prefer mobile data for banking", "Skip sensitive logins if unsure", "Turn off auto-join",
      "Use a trusted VPN if you have one", "Forget the network afterwards", nullptr, nullptr}},
    {"Account security check",
     {"Unique password per account", "2-step login on your email", "Check recovery email and phone", "Review signed-in devices",
      "Remove unused apps and access", "Save backup codes offline", nullptr, nullptr}},
    {"Travel day",
     {"Update devices before leaving", "Back up photos and files", "Lock screen on every device", "Carry your own charger and cable",
      "Note emergency contacts offline", "Log out of shared computers", nullptr, nullptr}},
};

int checklistTemplateCount() { return (int)(sizeof TEMPLATES / sizeof TEMPLATES[0]); }
const char *checklistTemplateName(int i) { return (i >= 0 && i < checklistTemplateCount()) ? TEMPLATES[i].name : ""; }

Checklist checklistTemplate(int i) {
  Checklist c;
  if (i < 0 || i >= checklistTemplateCount()) return c;
  c.title = TEMPLATES[i].name;
  for (const char *it : TEMPLATES[i].items)
    if (it) c.items.push_back({false, it});
  return c;
}

}  // namespace dk
