#include <unity.h>

#include <string>

#include "notes_logic.h"
#include "textutil.h"

using namespace dk;

void setUp() {}
void tearDown() {}

void test_text_helpers() {
  TEST_ASSERT_EQUAL_STRING("It's - fine...", sanitizeAscii("It\xe2\x80\x99s \xe2\x80\x93 fine\xe2\x80\xa6").c_str());
  TEST_ASSERT_EQUAL_STRING("a?b", sanitizeAscii("a\xf0\x9f\x98\x80" "b").c_str());
  auto w = wrapText("one two three four five", 9);
  TEST_ASSERT_EQUAL_UINT32(3, (uint32_t)w.size());
  TEST_ASSERT_EQUAL_STRING("one two", w[0].c_str());
  auto hard = wrapText("abcdefghij", 4);
  TEST_ASSERT_EQUAL_UINT32(3, (uint32_t)hard.size());
  TEST_ASSERT_EQUAL_STRING("hi", trim("  hi  ").c_str());
  TEST_ASSERT_EQUAL_STRING("abc", lower("AbC").c_str());
  TEST_ASSERT_EQUAL_UINT32(3, (uint32_t)splitWords("  a  b\tc ").size());
}

void test_layout_and_cursor_mapping() {
  std::string t = "hello world foo\nbar";
  auto L = layoutText(t, 8);
  // "hello" | "world" | "foo" | "bar"   (word wrap at a space, then the hard newline)
  TEST_ASSERT_EQUAL_UINT32(4, (uint32_t)L.size());
  TEST_ASSERT_EQUAL_UINT32(0, (uint32_t)L[0].start);
  TEST_ASSERT_EQUAL_UINT32(5, (uint32_t)L[0].end);
  TEST_ASSERT_EQUAL_UINT32(6, (uint32_t)L[1].start);
  Editor e(100);
  e.load(t);
  size_t r, c;
  e.rowCol(8, r, c);  // cursor at the very end, after "bar"
  TEST_ASSERT_EQUAL_UINT32(3, (uint32_t)r);
  TEST_ASSERT_EQUAL_UINT32(3, (uint32_t)c);
  e.up(8);
  e.rowCol(8, r, c);
  TEST_ASSERT_EQUAL_UINT32(2, (uint32_t)r);
  TEST_ASSERT_EQUAL_UINT32(3, (uint32_t)c);  // column kept, clamped to the shorter line
  for (int i = 0; i < 10; i++) e.up(8);
  e.rowCol(8, r, c);
  TEST_ASSERT_EQUAL_UINT32(0, (uint32_t)r);
  for (int i = 0; i < 10; i++) e.down(8);
  e.rowCol(8, r, c);
  TEST_ASSERT_EQUAL_UINT32(3, (uint32_t)r);
}

void test_layout_edge_cases() {
  TEST_ASSERT_EQUAL_UINT32(1, (uint32_t)layoutText("", 10).size());
  TEST_ASSERT_EQUAL_UINT32(2, (uint32_t)layoutText("a\n", 10).size());  // trailing newline = an empty last line
  auto L = layoutText("abcdefghijkl", 5);                                // no spaces: hard wrap
  TEST_ASSERT_EQUAL_UINT32(3, (uint32_t)L.size());
  TEST_ASSERT_EQUAL_UINT32(5, (uint32_t)L[0].end);
  TEST_ASSERT_EQUAL_UINT32(5, (uint32_t)L[1].start);
  // every cursor index belongs to exactly one visual line, even for a nasty mix
  std::string nasty = "  lead  spaces and averyveryveryverylongword here\n\n\nend ";
  auto N = layoutText(nasty, 10);
  for (size_t c = 0; c <= nasty.size(); c++) {
    int hits = 0;
    for (auto &v : N) hits += (c >= v.start && c < v.next);
    TEST_ASSERT_EQUAL_INT(1, hits);
  }
}

void test_editor_editing_and_limits() {
  Editor e(10);
  for (char ch : std::string("hello")) TEST_ASSERT_TRUE(e.insert(ch));
  TEST_ASSERT_TRUE(e.dirty());
  e.left();
  e.left();
  e.insert('X');
  TEST_ASSERT_EQUAL_STRING("helXlo", e.text().c_str());
  e.backspace();
  e.del();
  TEST_ASSERT_EQUAL_STRING("helo", e.text().c_str());
  TEST_ASSERT_FALSE(e.insert('\x01'));  // control characters are rejected
  TEST_ASSERT_FALSE(e.insert('\xe9'));  // non-ASCII is rejected (the built-in font is ASCII)
  for (int i = 0; i < 20; i++) e.insert('z');
  TEST_ASSERT_EQUAL_UINT32(10, (uint32_t)e.text().size());  // hard cap, never overflows
  e.markSaved();
  TEST_ASSERT_FALSE(e.dirty());
  Editor f(5);
  f.load("abcdefghijk");
  TEST_ASSERT_EQUAL_UINT32(5, (uint32_t)f.text().size());
  Editor g;
  g.backspace();
  g.del();
  g.left();
  g.up(10);
  TEST_ASSERT_EQUAL_UINT32(0, (uint32_t)g.text().size());
}

void test_file_names() {
  TEST_ASSERT_EQUAL_STRING("n0007.txt", noteFileName(NoteKind::Text, 7).c_str());
  TEST_ASSERT_EQUAL_STRING("c0123.chk", noteFileName(NoteKind::Checklist, 123).c_str());
  NoteKind k;
  uint32_t id;
  TEST_ASSERT_TRUE(parseNoteFileName("n0042.txt", k, id));
  TEST_ASSERT_EQUAL_UINT32(42, id);
  TEST_ASSERT_TRUE(k == NoteKind::Text);
  TEST_ASSERT_TRUE(parseNoteFileName("c0001.chk", k, id));
  TEST_ASSERT_TRUE(k == NoteKind::Checklist);
  for (const char *bad : {"n0042.tmp", "x0042.txt", "n00a2.txt", "n042.txt", "n0042.txt.tmp", "", "../n0042.txt"})
    TEST_ASSERT_FALSE(parseNoteFileName(bad, k, id));
}

void test_titles() {
  TEST_ASSERT_EQUAL_STRING("Shopping list", noteTitle("\n\n  Shopping list  \nmilk").c_str());
  TEST_ASSERT_EQUAL_STRING("(empty note)", noteTitle("  \n \n").c_str());
  TEST_ASSERT_EQUAL_STRING("(empty note)", noteTitle("").c_str());
  TEST_ASSERT_EQUAL_UINT32(10, (uint32_t)noteTitle("0123456789abcdef", 10).size());
}

void test_checklist_roundtrip_and_tolerance() {
  Checklist c;
  c.title = "Trip";
  c.items = {{false, "passport"}, {true, "charger"}};
  Checklist d = Checklist::parse(c.serialize());
  TEST_ASSERT_EQUAL_STRING("Trip", d.title.c_str());
  TEST_ASSERT_EQUAL_UINT32(2, (uint32_t)d.items.size());
  TEST_ASSERT_TRUE(d.items[1].done);
  TEST_ASSERT_EQUAL_INT(1, d.doneCount());
  Checklist g = Checklist::parse("garbage\n[?] nope\n[x]nospace\n\xff\xfe\n[ ] ok\r\n[x]   \n");
  TEST_ASSERT_EQUAL_STRING("Checklist", g.title.c_str());
  TEST_ASSERT_EQUAL_UINT32(1, (uint32_t)g.items.size());
  TEST_ASSERT_EQUAL_STRING("ok", g.items[0].text.c_str());
  std::string big = "# t\n";
  for (int i = 0; i < 40; i++) big += "[ ] item " + std::to_string(i) + "\n";
  TEST_ASSERT_EQUAL_UINT32(Checklist::kMaxItems, (uint32_t)Checklist::parse(big).items.size());
  TEST_ASSERT_TRUE(Checklist::parse("# " + std::string(200, 'a') + "\n").title.size() <= Checklist::kMaxTitleLen);
}

void test_builtin_checklists_are_valid() {
  TEST_ASSERT_TRUE(checklistTemplateCount() >= 4);
  for (int i = 0; i < checklistTemplateCount(); i++) {
    Checklist c = checklistTemplate(i);
    TEST_ASSERT_TRUE(c.title.size() > 0 && c.title.size() <= Checklist::kMaxTitleLen);
    TEST_ASSERT_TRUE(c.items.size() >= 5 && c.items.size() <= Checklist::kMaxItems);
    for (auto &it : c.items) TEST_ASSERT_TRUE(it.text.size() <= Checklist::kMaxItemLen);
    Checklist r = Checklist::parse(c.serialize());  // survives its own file format
    TEST_ASSERT_EQUAL_UINT32((uint32_t)c.items.size(), (uint32_t)r.items.size());
  }
  TEST_ASSERT_EQUAL_UINT32(0, (uint32_t)checklistTemplate(99).items.size());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_text_helpers);
  RUN_TEST(test_layout_and_cursor_mapping);
  RUN_TEST(test_layout_edge_cases);
  RUN_TEST(test_editor_editing_and_limits);
  RUN_TEST(test_file_names);
  RUN_TEST(test_titles);
  RUN_TEST(test_checklist_roundtrip_and_tolerance);
  RUN_TEST(test_builtin_checklists_are_valid);
  return UNITY_END();
}
