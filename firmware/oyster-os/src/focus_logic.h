// Focus timer + stopwatch. Pure logic with injected time (microseconds from a monotonic 64-bit clock), so the device can keep
// them running while the user navigates anywhere, and the host tests can prove the arithmetic.
#pragma once
#include <cstdint>
#include <vector>

namespace dk {

class FocusTimer {
 public:
  enum class State : uint8_t { Idle, Running, Paused, Done };
  static constexpr uint32_t kMinSec = 60, kMaxSec = 180 * 60;

  void setDuration(uint32_t sec);              // clamps to [1 min, 3 h]; ignored while Running/Paused
  uint32_t durationSec() const { return durSec_; }
  void start(int64_t nowUs);                   // Idle/Done: full duration; Paused: resume
  void pause(int64_t nowUs);                   // no-op unless Running
  void reset();                                // back to Idle with the same duration; clears the unacknowledged flag
  bool update(int64_t nowUs);                  // true exactly once, when the countdown reaches zero
  uint32_t remainingSec(int64_t nowUs) const;  // rounded UP, so "00:00" is only shown when it is really done
  State state() const { return state_; }
  bool needsAck() const { return needAck_; }   // finished and the user has not seen it yet
  void ack() { needAck_ = false; }
  uint32_t progressPermille(int64_t nowUs) const;  // 0..1000 elapsed

 private:
  State state_ = State::Idle;
  uint32_t durSec_ = 25 * 60;
  int64_t remainUs_ = 25LL * 60 * 1000000;  // valid unless Running
  int64_t endUs_ = 0;                       // valid while Running
  bool needAck_ = false;
};

class Stopwatch {
 public:
  static constexpr size_t kMaxLaps = 8;
  void start(int64_t nowUs);
  void stop(int64_t nowUs);
  void reset();
  bool lap(int64_t nowUs);                     // false when full or not running
  uint64_t elapsedMs(int64_t nowUs) const;
  bool running() const { return running_; }
  const std::vector<uint64_t> &laps() const { return laps_; }  // cumulative ms at each lap

 private:
  bool running_ = false;
  int64_t startUs_ = 0;
  int64_t accumUs_ = 0;
  std::vector<uint64_t> laps_;
};

// "MM:SS" below an hour, else "H:MM:SS" (buffer must hold 12 bytes).
void formatClock(uint32_t sec, char *out, size_t n);
// "MM:SS.t" for the stopwatch.
void formatStopwatch(uint64_t ms, char *out, size_t n);

}  // namespace dk
