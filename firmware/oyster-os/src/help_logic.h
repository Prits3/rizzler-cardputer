// Offline help for "Ask Oyster". The deck is standalone: this is a FIXED table of short answers matched by keywords.
// It is not an AI, and the screen always labels it as such. Pure logic: host-tested.
#pragma once
#include <string>

namespace dk {

struct LocalAnswer {
  std::string text;
  bool matched = false;  // false: nothing in the table fits (the text then lists what local help can do)
  int topic = -1;
};

LocalAnswer localHelp(const std::string &question);
// True when the player is asking for a game hint ("hint", "stuck", "clue", "what do I do"...). The UI answers these from the
// mission's own progressive hint ladder instead of the table, so points and position stay consistent.
bool wantsGameHint(const std::string &question);
int localTopicCount();
const char *localTopicAnswer(int i);  // for tests
const char *localTopicKeys(int i);    // for tests: space separated keywords, the first one is the topic's main word

}  // namespace dk
