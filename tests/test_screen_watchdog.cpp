// ARMOR-NODE-SOLAR-HMI host tests of the watchdog over the drawing task and of the Wi-Fi search made by another task (watchdog.guard, on by default).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

#include "check.hpp"
#include "../core/screen_watchdog.hpp"

using namespace armor::solarhmi::screenwatch;

static void test_off_changes_nothing() {
  CHECK(timeout_ms(false, 30) == 0);
  CHECK(timeout_ms(false, 1) == 0 && timeout_ms(false, 100000) == 0);
  CHECK(step(false, false) == Step::kNothing && step(false, true) == Step::kNothing);
  CHECK(!would_restart(false, 0, 1000000, 30000));
}

static void test_timeout_is_clamped() {
  CHECK(timeout_ms(true, 30) == 30000u);
  CHECK(timeout_ms(true, kMinTimeoutS) == 10000u && timeout_ms(true, kMaxTimeoutS) == 120000u);
  CHECK(timeout_ms(true, 0) == 10000u && timeout_ms(true, -5) == 10000u);   // never a watchdog that fires at once
  CHECK(timeout_ms(true, 100000) == 120000u);
  CHECK(timeout_valid(10) && timeout_valid(120) && !timeout_valid(9) && !timeout_valid(121));
  CHECK(kDefaultTimeoutS >= kMinTimeoutS && kDefaultTimeoutS <= kMaxTimeoutS);
  CHECK(kMinTimeoutS * 1000u >= 10u * kReportEveryMs);   // a busy drawing task has time for many reports
}

static void test_join_then_report() {
  CHECK(step(true, false) == Step::kJoin);
  CHECK(step(true, true) == Step::kReport);
}

static void test_a_stopped_screen_restarts_only_past_the_limit() {
  const std::uint32_t limit = timeout_ms(true, 30);
  CHECK(!would_restart(true, 1000, 1000 + 30000, limit));
  CHECK(would_restart(true, 1000, 1000 + 30001, limit));
  CHECK(!would_restart(true, 1000, 2000, limit));
  CHECK(!would_restart(true, 5000, 1000, limit));   // a clock that went back is not a stop
  CHECK(!would_restart(true, 0, 999999, 0));
}

static void test_scan_handoff() {
  ScanHandoff<std::vector<int>> scan;
  std::vector<int> out;
  CHECK(!scan.take(out));                      // nothing was asked
  scan.finish({1, 2});                         // an answer nobody asked for is dropped
  CHECK(!scan.take(out));
  CHECK(scan.begin() && scan.busy());
  CHECK(!scan.begin());                        // one search at a time
  CHECK(!scan.take(out));                      // still running
  scan.finish({7, 8, 9});
  CHECK(!scan.busy());
  CHECK(scan.take(out) && out.size() == 3 && out[2] == 9);
  CHECK(!scan.take(out));                      // the answer is given once
  CHECK(scan.begin());                         // and a new search can start
  scan.finish({});
  CHECK(scan.take(out) && out.empty());
}

static void test_scan_handoff_given_up() {
  ScanHandoff<std::vector<int>> scan;
  std::vector<int> out;
  CHECK(scan.begin());
  CHECK(!scan.begin());                        // the first search never answers
  scan.give_up();
  CHECK(!scan.busy());
  CHECK(!scan.take(out));
  CHECK(scan.begin());                         // the next search can start
  scan.give_up();
  scan.finish({4});                            // a late answer of the one let go is dropped
  CHECK(!scan.take(out));
}

static void test_scan_handoff_between_threads() {
  ScanHandoff<std::string> scan;
  CHECK(scan.begin());
  std::thread worker([&scan] { scan.finish("found"); });
  worker.join();
  std::string out;
  CHECK(scan.take(out) && out == "found");
}

int main() {
  test_off_changes_nothing();
  test_timeout_is_clamped();
  test_join_then_report();
  test_a_stopped_screen_restarts_only_past_the_limit();
  test_scan_handoff();
  test_scan_handoff_given_up();
  test_scan_handoff_between_threads();
  FINISH("screen_watchdog");
}
