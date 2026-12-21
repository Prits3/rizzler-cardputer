// Notes + checklists: text editor model, file naming, checklist format and built-in security checklists.
// Pure logic (no Arduino headers) so it is covered by host tests.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace dk {

// ---- editor -----------------------------------------------------------------------------------------------------
struct VLine {
  size_t start, end, next;  // [start,end) is shown; the cursor index c is on this line when start <= c < next
};
std::vector<VLine> layoutText(const std::string &t, size_t cols);

class Editor {
 public:
  explicit Editor(size_t maxLen = 2000) : max_(maxLen) {}
  void load(const std::string &s);
  const std::string &text() const { return t_; }
  size_t cursor() const { return cur_; }
  bool insert(char c);   // printable ASCII only; false when full or rejected
  bool newline() { return insert('\n'); }
  void backspace();
  void del();
  void left() { if (cur_ > 0) cur_--; }
  void right() { if (cur_ < t_.size()) cur_++; }
  void up(size_t cols) { moveRows(-1, cols); }
  void down(size_t cols) { moveRows(+1, cols); }
  void home(size_t cols);
  void end(size_t cols);
  void rowCol(size_t cols, size_t &row, size_t &col) const;
  bool dirty() const { return dirty_; }
  void markSaved() { dirty_ = false; }
  size_t maxLen() const { return max_; }

 private:
  void moveRows(int d, size_t cols);
  std::string t_;
  size_t cur_ = 0, max_;
  bool dirty_ = false;
};

// ---- note files ---------------------------------------------------------------------------------------------------
enum class NoteKind : uint8_t { Text, Checklist };
std::string noteFileName(NoteKind k, uint32_t id);                       // n0007.txt / c0007.chk
bool parseNoteFileName(const std::string &name, NoteKind &k, uint32_t &id);  // false for anything else (tmp files, junk)
std::string noteTitle(const std::string &text, size_t maxLen = 30);      // first non-blank line; "(empty note)" otherwise

// ---- checklists -----------------------------------------------------------------------------------------------------
struct CheckItem {
  bool done = false;
  std::string text;
};
struct Checklist {
  static constexpr size_t kMaxItems = 16, kMaxItemLen = 40, kMaxTitleLen = 28;
  std::string title;
  std::vector<CheckItem> items;
  int doneCount() const;
  std::string serialize() const;                       // "# title\n[x] item\n[ ] item\n"
  static Checklist parse(const std::string &s);        // tolerant: bad lines are skipped, limits enforced
};
int checklistTemplateCount();
const char *checklistTemplateName(int i);
Checklist checklistTemplate(int i);

}  // namespace dk
