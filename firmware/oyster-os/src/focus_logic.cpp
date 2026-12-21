#include "focus_logic.h"

#include <cstdio>

namespace dk {

void FocusTimer::setDuration(uint32_t sec) {
  if (state_ == State::Running || state_ == State::Paused) return;
  if (sec < kMinSec) sec = kMinSec;
  if (sec > kMaxSec) sec = kMaxSec;
  durSec_ = sec;
  remainUs_ = (int64_t)sec * 1000000;
  if (state_ == State::Done) state_ = State::Idle;
}

void FocusTimer::start(int64_t nowUs) {
  if (state_ == State::Running) return;
  if (state_ == State::Idle || state_ == State::Done) {
    remainUs_ = (int64_t)durSec_ * 1000000;
    needAck_ = false;
  }
  endUs_ = nowUs + remainUs_;
  state_ = State::Running;
}

void FocusTimer::pause(int64_t nowUs) {
  if (state_ != State::Running) return;
  remainUs_ = endUs_ - nowUs;
  if (remainUs_ < 0) remainUs_ = 0;
  state_ = State::Paused;
}

void FocusTimer::reset() {
  state_ = State::Idle;
  remainUs_ = (int64_t)durSec_ * 1000000;
  needAck_ = false;
}

bool FocusTimer::update(int64_t nowUs) {
  if (state_ != State::Running || nowUs < endUs_) return false;
  state_ = State::Done;
  remainUs_ = 0;
  needAck_ = true;
  return true;
}

uint32_t FocusTimer::remainingSec(int64_t nowUs) const {
  int64_t r = state_ == State::Running ? endUs_ - nowUs : remainUs_;
  if (r <= 0) return 0;
  return (uint32_t)((r + 999999) / 1000000);
}

uint32_t FocusTimer::progressPermille(int64_t nowUs) const {
  int64_t total = (int64_t)durSec_ * 1000000;
  int64_t r = state_ == State::Running ? endUs_ - nowUs : remainUs_;
  if (state_ == State::Done) r = 0;
  if (r < 0) r = 0;
  if (r > total) r = total;
  return (uint32_t)((total - r) * 1000 / total);
}

void Stopwatch::start(int64_t nowUs) {
  if (running_) return;
  startUs_ = nowUs;
  running_ = true;
}

void Stopwatch::stop(int64_t nowUs) {
  if (!running_) return;
  accumUs_ += nowUs - startUs_;
  running_ = false;
}

void Stopwatch::reset() {
  running_ = false;
  accumUs_ = 0;
  laps_.clear();
}

uint64_t Stopwatch::elapsedMs(int64_t nowUs) const {
  int64_t us = accumUs_ + (running_ ? nowUs - startUs_ : 0);
  return us <= 0 ? 0 : (uint64_t)us / 1000;
}

bool Stopwatch::lap(int64_t nowUs) {
  if (!running_ || laps_.size() >= kMaxLaps) return false;
  laps_.push_back(elapsedMs(nowUs));
  return true;
}

void formatClock(uint32_t sec, char *out, size_t n) {
  if (sec >= 3600) std::snprintf(out, n, "%u:%02u:%02u", (unsigned)(sec / 3600), (unsigned)(sec / 60 % 60), (unsigned)(sec % 60));
  else std::snprintf(out, n, "%02u:%02u", (unsigned)(sec / 60), (unsigned)(sec % 60));
}

void formatStopwatch(uint64_t ms, char *out, size_t n) {
  unsigned long long m = ms / 60000;
  std::snprintf(out, n, "%02llu:%02llu.%llu", m % 100, ms / 1000 % 60, ms / 100 % 10);
}

}  // namespace dk
