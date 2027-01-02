// ARMOR-NODE-SOLAR-HMI host tests - the order that resets the counters of a battery: the two steps, every refusal, every answer that does not come, and that nothing is sent twice.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <string>

#include "battery_order.hpp"
#include "check.hpp"
#include "panel_session.hpp"

using namespace armor::solarhmi;
using order::BatteryOrder;
using order::Job;
using order::Phase;
using order::Result;

namespace {
const std::string kId = "0123456789abcdef";
const std::string kSerial = "TESTSERIAL000001";

std::string shown(const std::string& stage, const std::string& extra = "") {
  return "{\"id\":\"" + kId + "\",\"node\":\"solar-1\",\"port\":2,\"op\":\"clear_stats\",\"stage\":\"" + stage + "\"" + extra + "}";
}

// An order that the server took (`step` 1), the node accepted (2), whose second step was typed (3) and taken (4).
BatteryOrder at(int step) {
  BatteryOrder o;
  CHECK(o.start("solar-1", 2, kSerial, "2468", 0));
  if (step < 1) return o;
  o.answered(o.next(100, true), {202, shown("arming")}, 200);
  if (step < 2) return o;
  o.answered(o.next(2000, true), {200, shown("armed", ",\"battery\":{\"model\":\"US3000C\"}")}, 2100);
  if (step < 3) return o;
  CHECK(o.execute(kSerial, "2468", 3000));
  if (step < 4) return o;
  o.answered(o.next(3100, true), {202, shown("starting")}, 3200);
  return o;
}

BatteryOrder ended(const std::string& stage, const std::string& extra = "") {
  BatteryOrder o = at(4);
  o.answered(o.next(5000, true), {200, shown(stage, extra)}, 5100);
  return o;
}
}  // namespace

int main() {
  // nothing is asked until a person types an order, and a value that cannot be sent starts nothing
  BatteryOrder empty;
  CHECK(empty.next(0, true).kind == Job::Kind::kNone);
  CHECK(!empty.start("solar 1", 2, kSerial, "2468", 0));
  CHECK(!empty.start("solar-1", 0, kSerial, "2468", 0));
  CHECK(!empty.start("solar-1", 11, kSerial, "2468", 0));
  CHECK(!empty.start("solar-1", 2, "", "2468", 0));
  CHECK(!empty.start("solar-1", 2, "a/b", "2468", 0));
  CHECK(!empty.start("solar-1", 2, kSerial, "12", 0));
  CHECK(!empty.start("solar-1", 2, kSerial, "24a8", 0));
  CHECK(!empty.execute(kSerial, "2468", 0));
  CHECK(empty.view().phase == Phase::kIdle);

  // the whole way: arm, the node accepts, execute, the node reports it done
  BatteryOrder o = at(0);
  CHECK(!o.start("solar-1", 3, kSerial, "2468", 0));   // one at a time
  Job job = o.next(100, true);
  CHECK(job.kind == Job::Kind::kArm && job.path == "/api/v1/panel/solar/battery-ops");
  CHECK(job.body == "{\"node\":\"solar-1\",\"port\":2,\"op\":\"clear_stats\",\"serial\":\"" + kSerial + "\",\"pin\":\"2468\"}");
  CHECK(o.next(150, true).kind == Job::Kind::kNone);   // not asked twice while it is on its way
  o.answered(job, {202, shown("arming")}, 200);
  CHECK(o.view().phase == Phase::kWaitingNode);
  job = o.next(1000, true);
  CHECK(job.kind == Job::Kind::kLook && job.path == std::string(order::kOrdersPath) + "/" + kId && job.body.empty());
  o.answered(job, {200, shown("arming")}, 1100);
  CHECK(o.view().phase == Phase::kWaitingNode);
  o.answered(o.next(2000, true), {200, shown("armed", ",\"battery\":{\"model\":\"US3000C\"}")}, 2100);
  CHECK(o.view().phase == Phase::kArmed && o.view().model == "US3000C" && std::string(order::status_key(o.view())) == "order_armed");
  CHECK(o.next(2200, true).kind == Job::Kind::kNone);   // the second step waits for the person
  CHECK(o.execute(kSerial, "2468", 3000));
  job = o.next(3100, true);
  CHECK(job.kind == Job::Kind::kExecute && job.path == std::string(order::kOrdersPath) + "/" + kId + "/execute");
  CHECK(job.body == "{\"serial\":\"" + kSerial + "\",\"pin\":\"2468\"}");
  o.answered(job, {202, shown("starting")}, 3200);
  CHECK(o.view().phase == Phase::kSent && std::string(order::status_key(o.view())) == "order_sent");
  o.dismiss();
  CHECK(o.view().phase == Phase::kSent);   // what left cannot be taken back
  o.answered(o.next(4000, true), {200, shown("running")}, 4100);
  o.answered(o.next(5000, true), {200, shown("done", ",\"outcome\":\"ok\"")}, 5100);
  CHECK(o.view().result == Result::kDone && std::string(order::status_key(o.view())) == "order_done");
  CHECK(o.next(6000, true).kind == Job::Kind::kNone);
  o.dismiss();
  CHECK(o.view().phase == Phase::kIdle);

  // what the node says at the end
  CHECK(ended("done", ",\"outcome\":\"partial\"").view().result == Result::kPartial);
  CHECK(ended("done", ",\"outcome\":\"failed\",\"code\":\"no_reply\"").view().result == Result::kFailed);
  CHECK(ended("done", ",\"outcome\":\"retry\"").view().result == Result::kFailed);
  CHECK(ended("done", ",\"outcome\":\"rejected\"").view().result == Result::kRefused);
  CHECK(ended("done").view().result == Result::kUnknown);
  CHECK(ended("rejected", ",\"refusal\":\"busy\"").view().code == "busy");
  CHECK(ended("lost", ",\"code\":\"node_went_quiet\"").view().result == Result::kUnknown);
  CHECK(ended("expired").view().result == Result::kNotSent);

  // refusals of the first step: said as such, with the server's reason
  for (const int status : {400, 401, 403, 404, 409, 429}) {
    BatteryOrder refused = at(0);
    refused.answered(refused.next(100, true), {status, "{\"code\":\"wrong_pin\"}"}, 200);
    CHECK(refused.view().result == Result::kRefused && refused.view().code == "wrong_pin");
    CHECK(refused.next(300, true).kind == Job::Kind::kNone);
  }
  BatteryOrder no_broker = at(0);
  no_broker.answered(no_broker.next(100, true), {503, "{\"code\":\"mqtt_unavailable\"}"}, 200);
  CHECK(no_broker.view().result == Result::kRefused);
  // no answer to the first step: the battery was not touched, and nothing is repeated
  for (const int status : {0, 500, 502}) {
    BatteryOrder silent = at(0);
    silent.answered(silent.next(100, true), {status, ""}, 200);
    CHECK(silent.view().result == Result::kNotSent);
    CHECK(silent.next(300, true).kind == Job::Kind::kNone);
  }
  BatteryOrder other = at(0);   // an answer about something else is not followed
  other.answered(other.next(100, true), {202, "{\"id\":\"0123456789abcdef\",\"node\":\"solar-1\",\"port\":3,\"op\":\"clear_stats\",\"stage\":\"arming\"}"}, 200);
  CHECK(other.view().result == Result::kNotSent && other.view().code == "bad_answer");

  // the node never answers the first step; the person takes too long with the second
  BatteryOrder quiet = at(1);
  quiet.answered(quiet.next(1000, true), {0, ""}, 1100);
  CHECK(quiet.view().phase == Phase::kWaitingNode);
  CHECK(quiet.next(200 + order::kNodeAnswerMs + 1, true).kind == Job::Kind::kNone);
  CHECK(quiet.view().result == Result::kNotSent && quiet.view().code == "no_node_answer");
  BatteryOrder slow = at(2);
  CHECK(!slow.execute(kSerial, "2468", 2100 + order::kArmedForMs + 1));
  slow.next(2100 + order::kArmedForMs + 1, true);
  CHECK(slow.view().result == Result::kNotSent && slow.view().code == "expired");
  BatteryOrder left = at(2);
  left.dismiss();
  CHECK(left.view().phase == Phase::kIdle && left.next(2200, true).kind == Job::Kind::kNone);

  // the switch turned off, or a step that waited too long for the link, leaves nothing
  BatteryOrder off = at(0);
  CHECK(off.next(100, false).kind == Job::Kind::kNone);
  CHECK(off.view().result == Result::kNotSent && off.view().code == "switch_off");
  BatteryOrder off_second = at(3);
  CHECK(off_second.next(3100, false).kind == Job::Kind::kNone);
  CHECK(off_second.view().result == Result::kNotSent);
  BatteryOrder late = at(3);
  CHECK(late.next(3000 + order::kSendWithinMs + 1, true).kind == Job::Kind::kNone);
  CHECK(late.view().result == Result::kNotSent && late.view().code == "too_late");

  // a refusal of the second step
  BatteryOrder wrong = at(3);
  wrong.answered(wrong.next(3100, true), {403, "{\"code\":\"wrong_pin\"}"}, 3200);
  CHECK(wrong.view().result == Result::kRefused);

  // no clear answer to the second step: it is followed, never sent again, and ends as unknown unless the server says how it went
  for (const int status : {0, 408, 500, 502, 200}) {
    BatteryOrder doubt = at(3);
    doubt.answered(doubt.next(3100, true), {status, ""}, 3200);
    CHECK(doubt.view().phase == Phase::kSent);
    Job look = doubt.next(4000, true);
    CHECK(look.kind == Job::Kind::kLook);
    doubt.answered(look, {200, shown("armed")}, 4100);   // the server has not seen it: still not known
    CHECK(doubt.view().phase == Phase::kSent);
    CHECK(doubt.next(3200 + order::kFinalAnswerMs + 1, true).kind == Job::Kind::kNone);
    CHECK(doubt.view().result == Result::kUnknown && std::string(order::status_key(doubt.view())) == "order_unknown");
  }
  BatteryOrder learned = at(3);
  learned.answered(learned.next(3100, true), {0, ""}, 3200);
  learned.answered(learned.next(4000, true), {200, shown("done", ",\"outcome\":\"ok\"")}, 4100);
  CHECK(learned.view().result == Result::kDone);
  BatteryOrder timed = at(4);   // taken, and then silence
  timed.answered(timed.next(4000, true), {0, ""}, 4100);
  timed.next(3200 + order::kFinalAnswerMs + 1, true);
  CHECK(timed.view().result == Result::kUnknown && timed.view().code == "no_final_answer");
  BatteryOrder gone = at(4);   // the server no longer knows it
  gone.answered(gone.next(4000, true), {404, ""}, 4100);
  CHECK(gone.view().result == Result::kUnknown);

  // an answer that comes for an order the person left is for nobody
  BatteryOrder stale = at(0);
  const Job old = stale.next(100, true);
  stale.dismiss();
  CHECK(stale.start("solar-1", 2, kSerial, "2468", 200));
  stale.answered(old, {202, shown("arming")}, 300);
  CHECK(stale.view().phase == Phase::kSendingArm);

  // a reason that is not a short word is not shown
  BatteryOrder odd = at(0);
  odd.answered(odd.next(100, true), {403, "{\"code\":\"<b>No</b>\"}"}, 200);
  CHECK(odd.view().code == "http_403");

  // the session sends an order once: a refused cookie is not answered by sending it again, and without a session nothing leaves
  int posts = 0, sign_ins = 0, sign_in_status = 200;
  PanelSession session(
      [&](bool, const std::string& path, const std::string&, const std::string&) {
        if (path == kSessionPath) {
          ++sign_ins;
          return RawAnswer{sign_in_status, "", sign_in_status == 200 ? "armor=x" : ""};
        }
        ++posts;
        return RawAnswer{401, "", ""};
      },
      "panel", "word");
  CHECK(session.post(order::kOrdersPath, "{}", 0).status == 401);
  CHECK(sign_ins == 1 && posts == 1);
  sign_in_status = 403;
  CHECK(session.post(order::kOrdersPath, "{}", 1).status == 401);
  CHECK(posts == 1);

  // clearing the stored errors: the same two steps, with its own name; anything else is refused before it leaves
  BatteryOrder faults;
  CHECK(!faults.start("solar-1", 2, kSerial, "2468", 0, "firmware_update"));
  CHECK(!faults.start("solar-1", 2, kSerial, "2468", 0, ""));
  CHECK(faults.view().phase == Phase::kIdle);
  CHECK(faults.start("solar-1", 2, kSerial, "2468", 0, order::kClearFaults));
  CHECK(faults.view().op == order::kClearFaults);
  const Job arm = faults.next(100, true);
  CHECK(arm.body == "{\"node\":\"solar-1\",\"port\":2,\"op\":\"fault_clear\",\"serial\":\"" + kSerial + "\",\"pin\":\"2468\"}");
  CHECK(order::op_ok("clear_stats") && order::op_ok("fault_clear") && !order::op_ok("set_limits"));

  CHECK(order::pin_ok("1234567890") && !order::pin_ok("12345678901"));   // the server takes 4 to 10 digits
  {   // the safety of the second step: a PIN badly written, a switch turned off or an order the person left never sends it
    BatteryOrder armed = at(2);
    CHECK(!armed.execute("", "2468", 3000) && !armed.execute(kSerial, "12", 3000) && !armed.execute(kSerial, "24a8", 3000));
    armed.dismiss();
    CHECK(!armed.execute(kSerial, "2468", 3000) && armed.next(3100, true).kind == Job::Kind::kNone);
    BatteryOrder lost = at(2);
    lost.answered(lost.next(lost.view().phase == Phase::kArmed ? 5000000 : 5000, true), {200, shown("lost")}, 5100);
    lost.next(2100 + order::kArmedForMs + 1, true);
    CHECK(!lost.execute(kSerial, "2468", 2100 + order::kArmedForMs + 2));
    BatteryOrder switched = at(2);
    CHECK(switched.execute(kSerial, "2468", 2500));
    CHECK(switched.next(2600, false).kind == Job::Kind::kNone && switched.view().result == Result::kNotSent);
    BatteryOrder other_serial = at(2);   // the serial typed at the second step goes as typed: the server compares it with the one prepared and refuses
    CHECK(other_serial.execute("OTHERSERIAL00002", "2468", 3000));
    const Job sent = other_serial.next(3100, true);
    CHECK(sent.body.find("OTHERSERIAL00002") != std::string::npos);
    other_serial.answered(sent, {403, "{\"code\":\"serial_mismatch\"}"}, 3200);
    CHECK(other_serial.view().result == Result::kRefused && other_serial.view().code == "serial_mismatch");
  }
  FINISH("battery_order");
}
