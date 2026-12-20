// ARMOR-NODE-SOLAR-HMI host tests - whether a new image is confirmed, waited for or rolled back.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <cstring>

#include "check.hpp"
#include "update_confirm.hpp"

using namespace armor::solarhmi::update_confirm;

int main() {
  // a normal start, or an image already confirmed: never touched, whatever else happens
  Facts normal;
  normal.needs_address = true;
  normal.up_s = 100000;
  CHECK(judge(normal, 300) == Verdict::kNothing);

  Facts facts;
  facts.pending = true;
  facts.screen_up = true;
  facts.needs_address = true;
  facts.has_address = true;
  facts.up_s = kMinRunS - 1;
  CHECK(judge(facts, 300) == Verdict::kWait);
  facts.up_s = kMinRunS;
  CHECK(judge(facts, 300) == Verdict::kConfirm);
  CHECK(std::strcmp(missing(facts), "nothing") == 0);

  facts.has_address = false;
  CHECK(judge(facts, 300) == Verdict::kWait);
  facts.up_s = 299;
  CHECK(judge(facts, 300) == Verdict::kWait);
  facts.up_s = 300;
  CHECK(judge(facts, 300) == Verdict::kGoBack);
  CHECK(std::strcmp(missing(facts), "no address from the network") == 0);
  facts.has_address = true;   // an address that arrives at the last look still counts
  CHECK(judge(facts, 300) == Verdict::kConfirm);

  facts.has_address = false;
  facts.needs_address = false;   // no network set up: nothing to wait for
  facts.up_s = kMinRunS;
  CHECK(judge(facts, 300) == Verdict::kConfirm);

  facts.screen_up = false;
  CHECK(judge(facts, 300) == Verdict::kWait);
  facts.up_s = 300;
  CHECK(judge(facts, 300) == Verdict::kGoBack);
  CHECK(std::strcmp(missing(facts), "the screen did not start") == 0);

  // a deadline shorter than the minimum run never rolls back an image before that
  facts.up_s = kMinRunS - 1;
  CHECK(judge(facts, 10) == Verdict::kWait);

  FINISH("test_update_confirm");
}
