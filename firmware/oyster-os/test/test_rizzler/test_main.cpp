#include <unity.h>

#include <set>
#include <string>

#include "rizzler_logic.h"
#include "textutil.h"

using namespace dk;

// Same timing as assets/rizzler/animation.json
static const ClipTiming CLIPS[4] = {{0, 4, {1000, 100, 100, 700}}, {4, 4, {650, 350, 650, 500}}, {8, 4, {350, 250, 250, 600}}, {12, 4, {700, 800, 800, 800}}};

void setUp() {}
void tearDown() {}

static void run(Pet &p, uint32_t from, uint32_t to, uint32_t stepMs = 10) {
  for (uint32_t t = from; (int32_t)(t - to) <= 0; t += stepMs) p.tick(t);
}

void test_idle_blinks_occasionally_and_never_faster_than_the_art_allows() {
  Pet p(CLIPS, 12345);
  p.event(PetEvent::Boot, 0);
  p.setSleepAfter(10 * 60 * 1000);
  int blinks = 0, last = -1;
  uint32_t lastChange = 0, minGap = 1u << 30;
  std::set<int> seen;
  for (uint32_t t = 0; t < 60000; t += 10) {
    p.tick(t);
    int f = p.frame();
    seen.insert(f);
    if (f != last) {
      if (f == 1) blinks++;
      if (last >= 0 && t - lastChange < minGap) minGap = t - lastChange;
      lastChange = t;
      last = f;
    }
  }
  for (int f : seen) TEST_ASSERT_TRUE(f >= 0 && f <= 3);   // idle uses only idle frames
  TEST_ASSERT_TRUE(blinks >= 10 && blinks <= 30);            // roughly every 2-4.6 s: occasional, not constant
  TEST_ASSERT_TRUE(minGap >= 90);                            // the 100 ms blink frames are the shortest steps
}

void test_sleepy_after_inactivity_and_wakes_on_input() {
  Pet p(CLIPS, 7);
  p.event(PetEvent::Boot, 0);
  run(p, 0, 59000);
  TEST_ASSERT_EQUAL_INT((int)Mood::Idle, (int)p.mood());
  run(p, 59000, 61000);
  TEST_ASSERT_EQUAL_INT((int)Mood::Sleepy, (int)p.mood());
  TEST_ASSERT_TRUE(p.frame() >= 12 && p.frame() <= 15);
  p.touch(70000);
  TEST_ASSERT_EQUAL_INT((int)Mood::Idle, (int)p.mood());
  TEST_ASSERT_TRUE(p.consumeWoke());
  TEST_ASSERT_FALSE(p.consumeWoke());  // reported exactly once
  p.touch(70010);                      // touching while awake is not a "wake"
  TEST_ASSERT_FALSE(p.consumeWoke());
}

void test_input_keeps_rizzler_awake() {
  Pet p(CLIPS, 3);
  p.event(PetEvent::Boot, 0);
  for (uint32_t t = 0; t < 300000; t += 10) {
    if (t % 30000 == 0) p.touch(t);
    p.tick(t);
    TEST_ASSERT_NOT_EQUAL((int)Mood::Sleepy, (int)p.mood());
  }
}

void test_help_curious_then_back_to_idle() {
  Pet p(CLIPS, 9);
  p.event(PetEvent::Boot, 0);
  p.event(PetEvent::HelpOpened, 1000);
  p.tick(1010);
  TEST_ASSERT_EQUAL_INT((int)Mood::Curious, (int)p.mood());
  TEST_ASSERT_TRUE(p.frame() >= 4 && p.frame() <= 7);
  run(p, 1010, 1000 + Pet::kCuriousMs + 50);
  TEST_ASSERT_EQUAL_INT((int)Mood::Idle, (int)p.mood());
}

void test_celebration_and_focus_announcement() {
  Pet p(CLIPS, 5);
  p.event(PetEvent::Boot, 0);
  p.event(PetEvent::MissionComplete, 100);
  p.tick(110);
  TEST_ASSERT_EQUAL_INT((int)Mood::Happy, (int)p.mood());
  TEST_ASSERT_TRUE(p.frame() >= 8 && p.frame() <= 11);
  run(p, 110, 100 + Pet::kHappyMs + 50);
  TEST_ASSERT_EQUAL_INT((int)Mood::Idle, (int)p.mood());

  // announcement lasts until acknowledged, even if Rizzler had fallen asleep
  Pet q(CLIPS, 5);
  q.event(PetEvent::Boot, 0);
  run(q, 0, 62000);
  TEST_ASSERT_EQUAL_INT((int)Mood::Sleepy, (int)q.mood());
  q.event(PetEvent::FocusDone, 63000);
  run(q, 63000, 80000);
  TEST_ASSERT_EQUAL_INT((int)Mood::Happy, (int)q.mood());
  q.acknowledge(80010);
  TEST_ASSERT_EQUAL_INT((int)Mood::Idle, (int)q.mood());
}

void test_millis_wrap_is_harmless() {
  Pet p(CLIPS, 11);
  uint32_t start = 0xFFFFFFFFu - 20000;  // wraps 20 s in
  p.event(PetEvent::Boot, start);
  run(p, start, start + 58000);
  TEST_ASSERT_EQUAL_INT((int)Mood::Idle, (int)p.mood());
  run(p, start + 58000, start + 62000);
  TEST_ASSERT_EQUAL_INT((int)Mood::Sleepy, (int)p.mood());
  p.event(PetEvent::HelpOpened, start + 63000);
  run(p, start + 63000, start + 63000 + Pet::kCuriousMs + 50);
  TEST_ASSERT_EQUAL_INT((int)Mood::Idle, (int)p.mood());
}

void test_long_stall_does_not_replay_history() {
  Pet p(CLIPS, 1);
  p.event(PetEvent::Boot, 0);
  p.tick(10);
  p.touch(600000);
  bool changed = p.tick(600000);  // ten minutes without a tick (a blocking operation): must return promptly
  (void)changed;
  TEST_ASSERT_TRUE(p.frame() >= 0 && p.frame() <= 15);
}

void test_bob_is_subtle() {
  Pet p(CLIPS, 2);
  p.event(PetEvent::Boot, 0);
  for (Mood m : {Mood::Idle, Mood::Curious, Mood::Happy, Mood::Sleepy}) {
    if (m == Mood::Curious) p.event(PetEvent::HelpOpened, 1000);
    if (m == Mood::Happy) p.event(PetEvent::Celebrate, 20000);
    for (uint32_t t = 0; t < 4000; t += 10) {
      p.tick(40000 + t);
      TEST_ASSERT_TRUE(p.bobY() >= -2 && p.bobY() <= 1);
    }
  }
}

void test_dialogue_rules() {
  Dialogue d(99);
  for (int s = 0; s <= (int)Say::Panel; s++) {
    Say say = (Say)s;
    int n = Dialogue::bankSize(say);
    TEST_ASSERT_TRUE(n >= 3 || say == Say::Panel);
    for (int i = 0; i < n; i++) {
      std::string l = Dialogue::line(say, i);
      TEST_ASSERT_TRUE(l.size() <= 76);
      TEST_ASSERT_TRUE(wrapText(l, 38).size() <= 2);  // fits the two-row speech bubble
      TEST_ASSERT_EQUAL_STRING(sanitizeAscii(l).c_str(), l.c_str());  // plain ASCII for the built-in font
    }
    const char *prev = nullptr;
    for (int i = 0; i < 400; i++) {
      const char *c = d.pick(say);
      TEST_ASSERT_NOT_NULL(c);
      TEST_ASSERT_TRUE(c != prev);  // never the same line twice in a row
      prev = c;
    }
  }
}

void test_talkativeness_gates_unrequested_speech() {
  TEST_ASSERT_TRUE(mayVolunteer(Say::Chatter, Talk::Chatty));
  TEST_ASSERT_FALSE(mayVolunteer(Say::Chatter, Talk::Quiet));
  TEST_ASSERT_FALSE(mayVolunteer(Say::Greet, Talk::Quiet));
  TEST_ASSERT_TRUE(mayVolunteer(Say::FocusDone, Talk::Quiet));
  TEST_ASSERT_TRUE(mayVolunteer(Say::MissionDone, Talk::Quiet));
  for (int s = 0; s <= (int)Say::Panel; s++) TEST_ASSERT_EQUAL((Say)s == Say::FocusDone, mayVolunteer((Say)s, Talk::Silent));
}

void test_progress_milestones() {
  Progress p;
  uint32_t first = p.onCaseClosed(40, 'C', 0);  // every captured flag counts, whatever the score
  TEST_ASSERT_TRUE(first & (1u << MS_FIRST_CASE));
  TEST_ASSERT_TRUE(first & (1u << MS_NO_HINTS));
  TEST_ASSERT_FALSE(first & (1u << MS_S_RANK));
  TEST_ASSERT_EQUAL_UINT32(1, p.casesClosed);
  TEST_ASSERT_EQUAL_UINT32(40, p.bestScore);
  uint32_t m = p.onCaseClosed(95, 'S', 0);
  TEST_ASSERT_FALSE(m & (1u << MS_FIRST_CASE));  // already earned
  TEST_ASSERT_TRUE(m & (1u << MS_S_RANK));
  TEST_ASSERT_FALSE(m & (1u << MS_NO_HINTS));  // the first capture had no hints, so it was earned already
  TEST_ASSERT_EQUAL_UINT32(0, p.onCaseClosed(96, 'S', 0));  // already earned: nothing new to announce
  TEST_ASSERT_EQUAL_CHAR('S', p.bestRank);
  for (int i = 0; i < 4; i++) p.onFocusDone(25);
  TEST_ASSERT_FALSE(p.has(MS_FOCUS_5));
  TEST_ASSERT_TRUE(p.onFocusDone(25) & (1u << MS_FOCUS_5));
  TEST_ASSERT_EQUAL_UINT32(125, p.focusMinutes);
  for (int i = 0; i < 4; i++) TEST_ASSERT_EQUAL_UINT32(0, p.onNoteSaved());
  TEST_ASSERT_TRUE(p.onNoteSaved() & (1u << MS_NOTES_5));
  TEST_ASSERT_TRUE(p.onAllLevelsDone() & (1u << MS_ALL_LEVELS));
  TEST_ASSERT_EQUAL_UINT32(0, p.onAllLevelsDone());
  TEST_ASSERT_TRUE(p.onOysterAsked() & (1u << MS_ASKED_OYSTER));
  TEST_ASSERT_EQUAL_UINT32(0, p.onOysterAsked());
  TEST_ASSERT_EQUAL_UINT32(2, p.oysterAsked);
  TEST_ASSERT_EQUAL_INT(MS_COUNT, p.earned());  // every milestone now earned
  TEST_ASSERT_EQUAL_INT('B', rankFor(55));
  TEST_ASSERT_EQUAL_INT('C', rankFor(54));
  TEST_ASSERT_EQUAL_INT('S', rankFor(90));
}

void test_progress_persistence_roundtrip_and_garbage() {
  Progress p;
  p.onCaseClosed(88, 'A', 2);
  p.onFocusDone(50);
  p.onNoteSaved();
  Progress q = Progress::parse(p.serialize());
  TEST_ASSERT_EQUAL_STRING(p.serialize().c_str(), q.serialize().c_str());
  for (const char *bad : {"", "garbage", "v2,1,2,S,4,5,6,7", "v1,1,2,S,4,5,6", "v1,x,2,S,4,5,6,7", "v1,1,999,Z,4,5,6,4294967295", "\x01\x02\xff"}) {
    Progress g = Progress::parse(bad);
    TEST_ASSERT_TRUE(g.bestScore <= 100);
    TEST_ASSERT_TRUE(g.flags < (1u << MS_COUNT));
    TEST_ASSERT_TRUE(std::string("SABC-").find(g.bestRank) != std::string::npos);
  }
  Progress partial = Progress::parse("v1,3,999,Z,4,5,6,63");  // out-of-range / unknown fields fall back, valid ones are kept
  TEST_ASSERT_EQUAL_UINT32(3, partial.casesClosed);
  TEST_ASSERT_EQUAL_UINT32(0, partial.bestScore);
  TEST_ASSERT_EQUAL_CHAR('-', partial.bestRank);
  TEST_ASSERT_EQUAL_UINT32(63, partial.flags);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_idle_blinks_occasionally_and_never_faster_than_the_art_allows);
  RUN_TEST(test_sleepy_after_inactivity_and_wakes_on_input);
  RUN_TEST(test_input_keeps_rizzler_awake);
  RUN_TEST(test_help_curious_then_back_to_idle);
  RUN_TEST(test_celebration_and_focus_announcement);
  RUN_TEST(test_millis_wrap_is_harmless);
  RUN_TEST(test_long_stall_does_not_replay_history);
  RUN_TEST(test_bob_is_subtle);
  RUN_TEST(test_dialogue_rules);
  RUN_TEST(test_talkativeness_gates_unrequested_speech);
  RUN_TEST(test_progress_milestones);
  RUN_TEST(test_progress_persistence_roundtrip_and_garbage);
  return UNITY_END();
}
