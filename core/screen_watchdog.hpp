// ARMOR-NODE-SOLAR-HMI - the rules of the watchdog over the drawing task and of the Wi-Fi search outside it (watchdog.guard, on by default). Nothing here has run on a board.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Today a drawing task that stops (a lock that is never given back, the search of Wi-Fi networks that waits for the radio inside the drawing task) leaves the screen frozen until the slow
// check of main/app_main.cpp (two minutes) restarts the board. With watchdog.guard on: (1) the task watchdog of the chip (TWDT) is set to PANIC and the drawing task is one of the tasks it
// watches, so a task that does not report within watchdog.seconds restarts the board at once with the usual report of the reason; (2) the search of Wi-Fi networks runs in a task of its
// own and the drawing task only picks up the answer, so the radio can never hold the drawing task. Off, nothing changes (how the screen was before the guard was on by default). These are the numbers and the decisions, tested on a computer.
#pragma once
#include <cstdint>
#include <mutex>
#include <utility>
#include <vector>

namespace armor::solarhmi::screenwatch {

constexpr int kMinTimeoutS = 10;       // the drawing task reports every second: ten seconds is ten reports missed
constexpr int kMaxTimeoutS = 120;      // more than the slow check that was there before
constexpr int kDefaultTimeoutS = 30;   // long enough for a flash write or a slow radio frame, short enough to be a restart a person notices
constexpr std::uint32_t kReportEveryMs = 1000;

constexpr bool timeout_valid(int seconds) { return seconds >= kMinTimeoutS && seconds <= kMaxTimeoutS; }

// The time the chip is told, in milliseconds; 0 when the guard is off (then nothing is changed).
constexpr std::uint32_t timeout_ms(bool enabled, int seconds) {
  if (!enabled) return 0;
  const int kept = seconds < kMinTimeoutS ? kMinTimeoutS : seconds > kMaxTimeoutS ? kMaxTimeoutS : seconds;
  return static_cast<std::uint32_t>(kept) * 1000u;
}

// What the drawing task does when its timer runs: nothing (guard off), joins the watched tasks (first time), or reports.
enum class Step { kNothing, kJoin, kReport };
constexpr Step step(bool guard_on, bool joined) {
  if (!guard_on) return Step::kNothing;
  return joined ? Step::kReport : Step::kJoin;
}

// Whether the chip would restart the board: the time since the last report is over the limit.
constexpr bool would_restart(bool guard_on, std::uint64_t last_report_ms, std::uint64_t now_ms, std::uint32_t limit_ms) {
  return guard_on && limit_ms != 0 && now_ms >= last_report_ms && now_ms - last_report_ms > limit_ms;
}

// The hand-over of a search made by another task: the drawing task asks (begin), the other task answers (finish), the drawing task picks the answer up (take). One search at a time; an
// answer nobody asked for is dropped; the answer is given once.
template <typename Result>
class ScanHandoff {
 public:
  bool begin() {
    std::lock_guard<std::mutex> guard(lock_);
    if (running_) return false;
    running_ = true;
    done_ = false;
    answer_ = Result{};
    return true;
  }
  void finish(Result answer) {
    std::lock_guard<std::mutex> guard(lock_);
    if (!running_) return;
    answer_ = std::move(answer);
    running_ = false;
    done_ = true;
  }
  bool take(Result& out) {
    std::lock_guard<std::mutex> guard(lock_);
    if (!done_) return false;
    out = std::move(answer_);
    done_ = false;
    return true;
  }
  // The page stopped waiting: the search is let go, so that the next one can start. An answer that comes later is dropped.
  void give_up() {
    std::lock_guard<std::mutex> guard(lock_);
    running_ = false;
    done_ = false;
    answer_ = Result{};
  }
  bool busy() const {
    std::lock_guard<std::mutex> guard(lock_);
    return running_;
  }

 private:
  mutable std::mutex lock_;
  bool running_ = false, done_ = false;
  Result answer_{};
};

}  // namespace armor::solarhmi::screenwatch
