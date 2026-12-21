#include <unity.h>

#include <string>

#include "help_logic.h"
#include "textutil.h"

using namespace dk;

void setUp() {}
void tearDown() {}

void test_topics_fit_and_never_contain_a_flag() {
  TEST_ASSERT_TRUE(localTopicCount() >= 60);
  for (int i = 0; i < localTopicCount(); i++) {
    std::string a = localTopicAnswer(i);
    TEST_ASSERT_TRUE(a.size() > 20 && a.size() < 330);
    // answers explain how to use flags but never contain a real flag
    TEST_ASSERT_TRUE(a.find("dotfiles_are") == std::string::npos && a.find("chmod_is_your") == std::string::npos && a.find("typo_squat") == std::string::npos);
  }
}

void test_matching() {
  TEST_ASSERT_TRUE(localHelp("how do I submit a flag?").matched);
  TEST_ASSERT_TRUE(localHelp("how do I submit a flag?").text.find("flag FLAG{...}") != std::string::npos);
  TEST_ASSERT_TRUE(localHelp("What does ls -a do").text.find("hidden") != std::string::npos);
  TEST_ASSERT_TRUE(localHelp("explain permissions").text.find("ls -l") != std::string::npos);
  TEST_ASSERT_TRUE(localHelp("chmod?").text.find("chmod +r") != std::string::npos);
  TEST_ASSERT_TRUE(localHelp("is this phishing").text.find("sender") != std::string::npos);
  TEST_ASSERT_TRUE(localHelp("do I need wifi or a laptop").text.find("fully on its own") != std::string::npos);
  TEST_ASSERT_TRUE(localHelp("what is ransomware").text.find("backups") != std::string::npos);
  TEST_ASSERT_TRUE(localHelp("explain sql injection").text.find("parameterised") != std::string::npos);
  TEST_ASSERT_TRUE(localHelp("what is a typosquat").text.find("one letter") != std::string::npos);
  TEST_ASSERT_TRUE(localHelp("is base64 encryption?").text.find("not encryption") != std::string::npos);
  TEST_ASSERT_TRUE(localHelp("are you an AI?").text.find("not an AI") != std::string::npos);
  TEST_ASSERT_TRUE(localHelp("PASSWORDS").matched);
  auto none = localHelp("what is the weather on mars");
  TEST_ASSERT_FALSE(none.matched);
  TEST_ASSERT_TRUE(none.text.find("fixed list") != std::string::npos);
  TEST_ASSERT_FALSE(localHelp("").matched);
  TEST_ASSERT_FALSE(localHelp(std::string(5000, 'z')).matched);
  localHelp("\x01\x02\xff\xfe");  // must not crash
}

void test_every_topic_is_reachable_by_its_main_word() {
  // the main (first) keyword of each topic, asked on its own, must give that topic's answer: catches collisions between topics
  for (int i = 0; i < localTopicCount(); i++) {
    std::string main = splitWords(localTopicKeys(i))[0];
    auto a = localHelp(main);
    if (!a.matched || a.topic != i) {
      printf("topic %d (%s) answered as %d\n", i, main.c_str(), a.topic);
    }
    TEST_ASSERT_TRUE(a.matched);
    TEST_ASSERT_EQUAL_INT(i, a.topic);
  }
}

void test_small_talk_and_menu() {
  for (const char *q : {"topics", "help", "what can you do", "menu", ""}) {
    auto a = localHelp(q);
    TEST_ASSERT_TRUE(a.text.find("not an AI") != std::string::npos);
    TEST_ASSERT_TRUE(a.text.find("GAME") != std::string::npos);
  }
  TEST_ASSERT_TRUE(localHelp("hello").text.find("not an AI") != std::string::npos);
  TEST_ASSERT_TRUE(localHelp("who are you").text.find("no cloud") != std::string::npos);
  TEST_ASSERT_TRUE(localHelp("thanks").matched);
  // nothing the helper says claims a live link
  for (const char *q : {"topics", "hello", "who are you", "nonsense words zzz"}) {
    std::string t = localHelp(q).text;
    TEST_ASSERT_TRUE(t.find("Settings > Oyster") == std::string::npos && t.find("pairing") == std::string::npos);
  }
}

void test_game_hint_requests() {
  for (const char *q : {"hint", "I'm stuck", "give me a clue", "what do I do now", "please help me", "HINTS?"}) TEST_ASSERT_TRUE(wantsGameHint(q));
  for (const char *q : {"what is chmod", "tell me about phishing", "how do I submit a flag"}) TEST_ASSERT_FALSE(wantsGameHint(q));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_topics_fit_and_never_contain_a_flag);
  RUN_TEST(test_matching);
  RUN_TEST(test_every_topic_is_reachable_by_its_main_word);
  RUN_TEST(test_small_talk_and_menu);
  RUN_TEST(test_game_hint_requests);
  return UNITY_END();
}
