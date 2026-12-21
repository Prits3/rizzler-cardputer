#include "game_logic.h"

#include <cstdlib>
#include <cstring>
#include <vector>

namespace dk {

int Game::levelsDone() const {
  int n = 0;
  for (auto &l : lv) n += l.done;
  return n;
}

int Game::onScore(int level, int score, char rank, bool newCapture) {
  if (level < 0 || level >= kLevelCount) return 0;
  if (score < 0) score = 0;
  if (score > 100) score = 100;
  LevelRec &r = lv[level];
  int gain = 0;
  if (score > r.best) {
    gain = score - r.best;
    r.best = (uint8_t)score;
    r.rank = rank;
    points += (uint32_t)gain;
  }
  if (newCapture) {
    r.done = true;
    if (r.wins < 60000) r.wins++;
  }
  return gain;
}

std::string Game::serialize() const {
  std::string s = "g1," + std::to_string(points);
  for (auto &l : lv) s += "," + std::to_string(l.best) + ":" + std::string(1, l.rank) + ":" + (l.done ? "1" : "0") + ":" + std::to_string(l.wins);
  return s;
}

static bool num(const std::string &t, uint32_t maxV, uint32_t &out) {
  if (t.empty() || t.size() > 9) return false;
  for (char c : t)
    if (c < '0' || c > '9') return false;
  uint32_t v = (uint32_t)std::strtoul(t.c_str(), nullptr, 10);
  if (v > maxV) return false;
  out = v;
  return true;
}

static std::vector<std::string> split(const std::string &s, char sep) {
  std::vector<std::string> t;
  size_t a = 0;
  while (true) {
    size_t b = s.find(sep, a);
    t.push_back(s.substr(a, b == std::string::npos ? std::string::npos : b - a));
    if (b == std::string::npos) break;
    a = b + 1;
  }
  return t;
}

Game Game::parse(const std::string &s) {
  Game g;
  auto t = split(s, ',');
  // Tolerant on purpose: a record saved by a build with fewer levels (an update added one) or more levels (a downgrade) keeps every level it has.
  if (t.size() < 2 || t[0] != "g1") return g;
  uint32_t v;
  if (num(t[1], 100000000, v)) g.points = v;
  for (int i = 0; i < kLevelCount && 2 + (size_t)i < t.size(); i++) {
    auto f = split(t[2 + i], ':');
    if (f.size() != 4) continue;
    LevelRec &r = g.lv[i];
    if (num(f[0], 100, v)) r.best = (uint8_t)v;
    if (f[1].size() == 1 && std::strchr("SABC-", f[1][0])) r.rank = f[1][0];
    r.done = f[2] == "1";
    if (num(f[3], 60000, v)) r.wins = (uint16_t)v;
  }
  return g;
}

}  // namespace dk
