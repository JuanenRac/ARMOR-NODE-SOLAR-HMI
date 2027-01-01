// ARMOR-NODE-SOLAR-HMI host tests - the hand-over of the kept service orders to the server: what each answer means and that one order at a time is sent.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "check.hpp"
#include "service_delivery.hpp"

using namespace armor::solarhmi::service_delivery;

int main() {
  CHECK(verdict(202, "") == Verdict::kTaken && verdict(200, "") == Verdict::kTaken);
  for (int status : {0, -1, 401, 429, 500, 503}) CHECK(verdict(status, "") == Verdict::kLater);
  CHECK(verdict(403, "{\"code\":\"service_disabled\"}") == Verdict::kLater);
  CHECK(verdict(403, "{\"code\":\"administrator_needed\"}") == Verdict::kRefused && verdict(409, "{\"code\":\"busy\"}") == Verdict::kRefused && verdict(400, "") == Verdict::kRefused);
  // a step or an answer that finds the node still busy waits; a step to "verifying" the node already took is done; a start on a group that has a session stays refused
  const std::string step = R"({"op":"step","to":"verifying"})", other = R"({"op":"step","to":"removed"})", start = R"({"op":"start"})";
  CHECK(verdict(409, "{\"code\":\"busy\"}", step) == Verdict::kLater && verdict(409, "{\"code\":\"busy\"}", start) == Verdict::kRefused);
  CHECK(verdict(409, "{\"code\":\"wrong_phase\"}", step) == Verdict::kTaken && verdict(409, "{\"code\":\"wrong_phase\"}", other) == Verdict::kRefused);
  {
    Sender sender;
    sender.offer(start);
    sender.answered(start, 403, "{\"code\":\"administrator_needed\"}", 0);   // let go at once
    CHECK(sender.done(start) && sender.refused() && sender.handover(start) == Handover::kLetGo && sender.handover(step) == Handover::kKeep);
  }

  Sender s;
  CHECK(s.due(0).empty());
  s.offer("one");
  CHECK(s.due(0) == "one");
  s.answered("one", 0, "", 0);
  CHECK(s.due(kRetryMs - 1).empty() && s.due(kRetryMs) == "one" && !s.done("one"));
  s.offer("one");   // offered again every turn: the wait stands
  CHECK(s.due(1).empty());
  s.answered("other", 202, "", 1);
  CHECK(!s.done("one"));
  s.answered("one", 202, "", kRetryMs);
  CHECK(s.done("one") && !s.refused() && s.due(kRetryMs * 5).empty());
  s.offer("two");
  CHECK(!s.done("two") && s.due(0) == "two");
  for (int i = 0; i < kTries * 2; ++i) s.answered("two", 0, "", i);   // no answer never gives up
  CHECK(!s.done("two"));
  for (int i = 0; i < kTries - 1; ++i) s.answered("two", 409, "", i);
  CHECK(!s.done("two"));
  s.answered("two", 409, "", 99);
  CHECK(s.done("two") && s.refused());
  if (failures) return 1;
  std::printf("test_service_delivery: %d checks, 0 failed\n", checks);
  return 0;
}
