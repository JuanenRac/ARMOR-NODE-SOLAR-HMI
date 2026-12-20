// ARMOR-NODE-SOLAR-HMI host tests of the rescue network of a fixed address whose gateway does not answer (rescue.on, off by default).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <cstdint>
#include <string>

#include "check.hpp"
#include "../core/gateway_rescue.hpp"

namespace gr = armor::solarhmi::gatewayrescue;

static void test_applies() {
  CHECK(gr::applies(true, true, true, false) && gr::applies(true, true, false, true) && gr::applies(true, true, true, true));
  CHECK(!gr::applies(false, true, true, true));    // switched off
  CHECK(!gr::applies(true, false, true, true));    // an image without the radio has no access point to open
  CHECK(!gr::applies(true, true, false, false));   // DHCP everywhere: nothing to correct
  CHECK(gr::answered(true, false) && gr::answered(false, true) && !gr::answered(false, false));
  CHECK(gr::ping_round_answered(1) && gr::ping_round_answered(3) && !gr::ping_round_answered(0));
  CHECK(gr::after_valid(120) && gr::after_valid(3600) && !gr::after_valid(119) && !gr::after_valid(3601));
  CHECK(gr::kDefaultAfterS >= gr::kMinAfterS && gr::kDefaultAfterS <= gr::kMaxAfterS);
}

static void test_never_opens_before_the_time() {
  gr::Watch watch(300);
  std::uint64_t now = 0;
  for (; now < gr::kGraceMs; now += gr::kProbeEveryMs) CHECK(watch.look(now, false, false) == gr::Action::kNone);   // the grace after a start
  const std::uint64_t first_silence = now;
  for (; now < first_silence + 299u * 1000u; now += gr::kProbeEveryMs) CHECK(watch.look(now, false, false) == gr::Action::kNone);
  CHECK(!watch.open());
}

static void test_opens_after_the_time_and_closes_when_answered() {
  gr::Watch watch(120);
  std::uint64_t now = gr::kGraceMs;
  gr::Action action = gr::Action::kNone;
  for (int round = 0; round < 40 && action != gr::Action::kOpen; ++round, now += gr::kProbeEveryMs) action = watch.look(now, false, false);
  CHECK(action == gr::Action::kOpen && watch.open());
  CHECK(watch.look(now, false, false) == gr::Action::kNone);   // asked once: it does not open again
  // answered rounds in a row close it, not before
  for (int good = 1; good < gr::kGoodRoundsToClose; ++good) {
    now += gr::kProbeEveryMs;
    CHECK(watch.look(now, true, false) == gr::Action::kNone && watch.open());
  }
  now += gr::kProbeEveryMs;
  CHECK(watch.look(now, true, false) == gr::Action::kClose && !watch.open());
}

static void test_a_short_answer_restarts_the_count() {
  gr::Watch watch(120);
  std::uint64_t now = gr::kGraceMs;
  for (int round = 0; round < 6; ++round, now += gr::kProbeEveryMs) CHECK(watch.look(now, false, false) == gr::Action::kNone);
  CHECK(watch.look(now, true, false) == gr::Action::kNone);   // one answer: the silence starts again
  now += gr::kProbeEveryMs;
  for (int round = 0; round < 6; ++round, now += gr::kProbeEveryMs) CHECK(watch.look(now, false, false) == gr::Action::kNone);
  CHECK(!watch.open());
}

static void test_an_answer_that_comes_and_goes_keeps_it_open() {
  gr::Watch watch(120);
  std::uint64_t now = gr::kGraceMs;
  gr::Action action = gr::Action::kNone;
  for (int round = 0; round < 40 && action != gr::Action::kOpen; ++round, now += gr::kProbeEveryMs) action = watch.look(now, false, false);
  CHECK(action == gr::Action::kOpen);
  for (int round = 0; round < 10; ++round) {   // answered, silent, answered, silent...: never three in a row
    now += gr::kProbeEveryMs;
    CHECK(watch.look(now, round % 2 == 0, false) == gr::Action::kNone && watch.open());
  }
}

static void test_an_update_in_progress_is_not_cut() {
  gr::Watch watch(120);
  std::uint64_t now = gr::kGraceMs;
  gr::Action action = gr::Action::kNone;
  for (int round = 0; round < 40 && action != gr::Action::kOpen; ++round, now += gr::kProbeEveryMs) action = watch.look(now, false, false);
  CHECK(action == gr::Action::kOpen);
  for (int round = 0; round < 6; ++round, now += gr::kProbeEveryMs) CHECK(watch.look(now, true, true) == gr::Action::kNone && watch.open());   // answered, but an update runs
  CHECK(watch.look(now, true, false) == gr::Action::kClose);
}

static void test_a_failed_opening_is_asked_for_again() {
  gr::Watch watch(120);
  std::uint64_t now = gr::kGraceMs;
  gr::Action action = gr::Action::kNone;
  for (int round = 0; round < 40 && action != gr::Action::kOpen; ++round, now += gr::kProbeEveryMs) action = watch.look(now, false, false);
  CHECK(action == gr::Action::kOpen);
  watch.open_failed();
  CHECK(!watch.open());
  now += gr::kProbeEveryMs;
  CHECK(watch.look(now, false, false) == gr::Action::kOpen);
}

static void test_the_time_is_clamped() {
  gr::Watch short_watch(1);   // never shorter than the minimum
  std::uint64_t now = gr::kGraceMs;
  for (int round = 0; round < 3; ++round, now += gr::kProbeEveryMs) CHECK(short_watch.look(now, false, false) == gr::Action::kNone);
  gr::Watch long_watch(1000000);   // never longer than the maximum
  now = gr::kGraceMs;
  long_watch.look(now, false, false);
  now += static_cast<std::uint64_t>(gr::kMaxAfterS) * 1000u;
  CHECK(long_watch.look(now, false, false) == gr::Action::kOpen);
}

static void test_the_name_and_the_password() {
  const std::uint8_t tail[3] = {0x0A, 0xBC, 0x09};
  CHECK(gr::rescue_ssid(tail) == "ARMOR-SOLAR-0ABC09");
  std::uint8_t random[gr::kPasswordLength];
  for (std::size_t i = 0; i < sizeof random; ++i) random[i] = static_cast<std::uint8_t>(i * 37u + 5u);
  const std::string password = gr::rescue_password(random, sizeof random);
  CHECK(password.size() == gr::kPasswordLength && password.size() >= 8);   // WPA2: never an open network
  for (const char c : password) CHECK((c >= 'A' && c <= 'Z') || (c >= '2' && c <= '9'));
  CHECK(password.find('0') == std::string::npos && password.find('O') == std::string::npos && password.find('1') == std::string::npos && password.find('I') == std::string::npos);
  CHECK(gr::rescue_password(random, gr::kPasswordLength - 1).empty() && gr::rescue_password(nullptr, 20).empty());   // too little randomness: no password, no network
}

static void test_the_ping_of_the_screen_itself_counts_for_nothing() {
  CHECK(gr::ping_tells(false, gr::kRescueAddress) && gr::ping_tells(true, 0xC0A80001u));
  CHECK(!gr::ping_tells(true, gr::kRescueAddress));   // a gateway at 192.168.4.1 is the screen's own access point once the rescue network is open
}

int main() {
  test_applies();
  test_never_opens_before_the_time();
  test_opens_after_the_time_and_closes_when_answered();
  test_a_short_answer_restarts_the_count();
  test_an_answer_that_comes_and_goes_keeps_it_open();
  test_an_update_in_progress_is_not_cut();
  test_a_failed_opening_is_asked_for_again();
  test_the_time_is_clamped();
  test_the_name_and_the_password();
  test_the_ping_of_the_screen_itself_counts_for_nothing();
  FINISH("gateway_rescue");
}
