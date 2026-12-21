#include <unity.h>

#include <cstring>

#include "focus_logic.h"

using namespace dk;
static const int64_t S = 1000000;  // microseconds per second

void setUp() {}
void tearDown() {}

void test_countdown_is_exact_and_fires_once() {
  FocusTimer t;
  t.setDuration(25 * 60);
  TEST_ASSERT_EQUAL_UINT32(25 * 60, t.remainingSec(0));
  t.start(5 * S);
  TEST_ASSERT_EQUAL_UINT32(25 * 60, t.remainingSec(5 * S));
  TEST_ASSERT_EQUAL_UINT32(25 * 60, t.remainingSec(5 * S + 1));         // rounds up: never shows 24:59 early
  TEST_ASSERT_EQUAL_UINT32(25 * 60 - 1, t.remainingSec(5 * S + 1000001));
  TEST_ASSERT_FALSE(t.update(5 * S + 25 * 60 * S - 1));
  TEST_ASSERT_TRUE(t.update(5 * S + 25 * 60 * S));
  TEST_ASSERT_FALSE(t.update(5 * S + 25 * 60 * S + 10 * S));            // exactly once
  TEST_ASSERT_EQUAL_UINT32(0, t.remainingSec(100000 * S));
  TEST_ASSERT_TRUE(t.needsAck());
  t.ack();
  TEST_ASSERT_FALSE(t.needsAck());
  TEST_ASSERT_EQUAL_INT((int)FocusTimer::State::Done, (int)t.state());
}

void test_pause_resume_keeps_remaining_time() {
  FocusTimer t;
  t.setDuration(10 * 60);
  t.start(0);
  t.pause(100 * S);                                   // 500 s left
  TEST_ASSERT_EQUAL_UINT32(500, t.remainingSec(100 * S));
  TEST_ASSERT_EQUAL_UINT32(500, t.remainingSec(9999 * S));  // frozen while paused
  TEST_ASSERT_FALSE(t.update(9999 * S));
  t.start(1000 * S);                                   // resume
  TEST_ASSERT_EQUAL_UINT32(500, t.remainingSec(1000 * S));
  TEST_ASSERT_TRUE(t.update(1500 * S));
}

void test_long_uptime_arithmetic_is_64_bit() {
  FocusTimer t;
  int64_t base = 60LL * 24 * 3600 * S;  // 60 days of uptime: a 32-bit millisecond counter would have wrapped
  t.setDuration(3 * 3600);
  t.start(base);
  TEST_ASSERT_EQUAL_UINT32(3 * 3600 - 1, t.remainingSec(base + 1 * S));
  TEST_ASSERT_TRUE(t.update(base + 3 * 3600 * S));
}

void test_duration_limits_and_locking() {
  FocusTimer t;
  t.setDuration(1);
  TEST_ASSERT_EQUAL_UINT32(60, t.durationSec());
  t.setDuration(99999999);
  TEST_ASSERT_EQUAL_UINT32(180 * 60, t.durationSec());
  t.setDuration(300);
  t.start(0);
  t.setDuration(900);                      // ignored while running
  TEST_ASSERT_EQUAL_UINT32(300, t.durationSec());
  t.reset();
  TEST_ASSERT_EQUAL_INT((int)FocusTimer::State::Idle, (int)t.state());
  TEST_ASSERT_EQUAL_UINT32(300, t.remainingSec(12345));
  TEST_ASSERT_EQUAL_UINT32(0, t.progressPermille(0));
  t.start(0);
  TEST_ASSERT_EQUAL_UINT32(500, t.progressPermille(150 * S));
}

void test_stopwatch_and_laps() {
  Stopwatch w;
  TEST_ASSERT_EQUAL_UINT64(0, w.elapsedMs(123456));
  TEST_ASSERT_FALSE(w.lap(0));                          // not running
  w.start(10 * S);
  TEST_ASSERT_EQUAL_UINT64(1500, w.elapsedMs(10 * S + 1500000));
  TEST_ASSERT_TRUE(w.lap(12 * S));
  w.stop(15 * S);
  TEST_ASSERT_EQUAL_UINT64(5000, w.elapsedMs(999 * S));  // frozen
  w.start(100 * S);
  TEST_ASSERT_EQUAL_UINT64(7000, w.elapsedMs(102 * S));  // accumulates across stop/start
  for (int i = 0; i < 20; i++) w.lap(103 * S);
  TEST_ASSERT_EQUAL_UINT32(Stopwatch::kMaxLaps, (uint32_t)w.laps().size());
  w.reset();
  TEST_ASSERT_EQUAL_UINT64(0, w.elapsedMs(200 * S));
  TEST_ASSERT_EQUAL_UINT32(0, (uint32_t)w.laps().size());
}

void test_formatting() {
  char b[16];
  formatClock(25 * 60, b, sizeof b);
  TEST_ASSERT_EQUAL_STRING("25:00", b);
  formatClock(59, b, sizeof b);
  TEST_ASSERT_EQUAL_STRING("00:59", b);
  formatClock(3661, b, sizeof b);
  TEST_ASSERT_EQUAL_STRING("1:01:01", b);
  formatStopwatch(61234, b, sizeof b);
  TEST_ASSERT_EQUAL_STRING("01:01.2", b);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_countdown_is_exact_and_fires_once);
  RUN_TEST(test_pause_resume_keeps_remaining_time);
  RUN_TEST(test_long_uptime_arithmetic_is_64_bit);
  RUN_TEST(test_duration_limits_and_locking);
  RUN_TEST(test_stopwatch_and_laps);
  RUN_TEST(test_formatting);
  return UNITY_END();
}
