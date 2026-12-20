// ARMOR-NODE-SOLAR-HMI host tests - the history of the orders (what is kept, that no PIN nor whole serial number is), the orders that end into it, and the figures of the PIN session
// that come from the settings file.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <string>

#include "battery_order.hpp"
#include "check.hpp"
#include "order_log.hpp"
#include "panel_config.hpp"
#include "panel_console.hpp"
#include "pin_gate.hpp"

using namespace armor::solarhmi;
using order::BatteryOrder;
using order::LogEntry;
using order::OrderLog;

namespace {
LogEntry entry(const std::string& result, int number = 1) {
  LogEntry e;
  e.wall_s = 1800000000 + number;
  e.uptime_s = static_cast<std::uint32_t>(number);
  e.op = "clear_stats";
  e.node = "solar-1";
  e.port = 2;
  e.serial_tail = "XYZ1234";
  e.result = result;
  e.code = "";
  return e;
}
const std::string kId = "0123456789abcdef";
std::string shown(const std::string& stage, const std::string& extra = "") {
  return "{\"id\":\"" + kId + "\",\"node\":\"solar-1\",\"port\":2,\"op\":\"clear_stats\",\"stage\":\"" + stage + "\"" + extra + "}";
}
}  // namespace

int main() {
  // a line keeps the last four characters of the serial number and nothing else that the network could have written
  OrderLog log;
  CHECK(log.size() == 0 && !log.dirty());
  CHECK(log.add(entry("done")));
  CHECK(log.dirty() && log.size() == 1);
  CHECK(log.newest(0)->serial_tail == "1234");
  LogEntry odd = entry("refused");
  odd.code = "bad <code> \"x\"\n";
  CHECK(log.add(odd) && log.newest(0)->code == "badcodex");
  CHECK(!log.add(entry("")));                       // a line without a result is not a line
  LogEntry far = entry("done");
  far.port = 11;
  CHECK(!log.add(far));

  // newest first, forty at most, the oldest go
  OrderLog many;
  for (int i = 1; i <= 55; ++i) CHECK(many.add(entry("done", i)));
  CHECK(many.size() == OrderLog::kMost);
  CHECK(many.newest(0)->uptime_s == 55 && many.newest(OrderLog::kMost - 1)->uptime_s == 16 && many.newest(OrderLog::kMost) == nullptr);

  // what is written is read back the same, and a restart leaves nothing "to be saved"
  const std::string json = many.to_json();
  OrderLog back;
  CHECK(back.from_json(json) && !back.dirty() && back.size() == OrderLog::kMost);
  CHECK(back.newest(0)->uptime_s == 55 && back.newest(0)->wall_s == 1800000055 && back.newest(0)->op == "clear_stats" && back.newest(0)->port == 2);
  CHECK(back.to_json() == json);
  CHECK(json.size() < 8192);                         // it fits in what main/order_store.cpp keeps
  // a text that is not a history changes nothing
  OrderLog keep;
  keep.add(entry("done"));
  CHECK(!keep.from_json("not json") && !keep.from_json("{}") && !keep.from_json("[1]") && keep.size() == 1);

  // no PIN reaches the history: an order that was typed with one ends without it
  BatteryOrder o;
  CHECK(o.start("solar-1", 2, "TESTSERIAL000001", "246813", 0));
  o.answered(o.next(100, true), {403, "{\"code\":\"pin_wrong\"}"}, 200);
  const std::vector<order::Ended> ended = o.take_ended();
  CHECK(ended.size() == 1 && ended[0].result == "refused" && ended[0].code == "pin_wrong" && ended[0].serial_tail == "0001" && ended[0].node == "solar-1" && ended[0].port == 2);
  CHECK(o.take_ended().empty());                     // taken once
  OrderLog from_order;
  from_order.add(LogEntry{1800000000, 5, ended[0].op, ended[0].node, ended[0].port, ended[0].serial_tail, ended[0].result, ended[0].code});
  CHECK(from_order.to_json().find("246813") == std::string::npos && from_order.to_json().find("TESTSERIAL") == std::string::npos);

  // every way an order ends is told once: done, not sent (the switch went off) and dropped before it left
  BatteryOrder done;
  CHECK(done.start("solar-1", 2, "TESTSERIAL000001", "2468", 0));
  done.answered(done.next(100, true), {202, shown("arming")}, 200);
  done.answered(done.next(2000, true), {200, shown("armed", ",\"battery\":{\"model\":\"US3000C\"}")}, 2100);
  CHECK(done.take_ended().empty());                  // still on its way
  CHECK(done.execute("TESTSERIAL000001", "2468", 3000));
  done.answered(done.next(3100, true), {202, shown("starting")}, 3200);
  done.answered(done.next(5000, true), {200, shown("done", ",\"outcome\":\"ok\"")}, 5100);
  const std::vector<order::Ended> finished = done.take_ended();
  CHECK(finished.size() == 1 && finished[0].result == "done" && finished[0].code.empty());

  BatteryOrder off;
  CHECK(off.start("solar-1", 3, "TESTSERIAL000002", "2468", 0, order::kClearFaults));
  (void)off.next(100, false);                        // the switch is off when the step would leave
  const std::vector<order::Ended> cut = off.take_ended();
  CHECK(cut.size() == 1 && cut[0].result == "not_sent" && cut[0].code == "switch_off" && cut[0].op == "fault_clear" && cut[0].port == 3);

  BatteryOrder dropped;
  CHECK(dropped.start("solar-1", 2, "TESTSERIAL000003", "2468", 0));
  dropped.dismiss();
  const std::vector<order::Ended> gone = dropped.take_ended();
  CHECK(gone.size() == 1 && gone[0].result == "not_sent" && gone[0].code == "dismissed");
  dropped.dismiss();                                 // nothing is on its way now
  CHECK(dropped.take_ended().empty());

  // the time the settings stay open and the lock figures come from the settings file, inside their ranges, with the usual ones by default
  const PanelConfig usual;
  const PinPolicy by_default = pin_policy(usual);
  CHECK(by_default.idle_ms == 300000 && by_default.session_ms == 300000 && by_default.attempts == 3 && by_default.lock_ms == 60000);
  CHECK(!usual.battery_orders);                      // the master switch is off until a person turns it on at the screen
  PanelConfig changed = usual;
  changed.pin_unlock_min = 1;
  changed.pin_attempts = 5;
  changed.pin_lock_s = 30;
  const PanelConfig again = read_config(config_json(changed));
  CHECK(again.pin_unlock_min == 1 && again.pin_attempts == 5 && again.pin_lock_s == 30);
  const PanelConfig wild = read_config("{\"pin_unlock_min\":7,\"pin_attempts\":0,\"pin_lock_s\":3}");
  CHECK(wild.pin_unlock_min == 5 && wild.pin_attempts == 3 && wild.pin_lock_s == 60);
  PanelConfig typed;
  for (const int minutes : {1, 5, 60}) {
    const std::string value = std::to_string(minutes);
    CHECK(console_line(typed, "set pin.unlock " + value).action == ConsoleAction::kSave && typed.pin_unlock_min == minutes && screen_value(typed, "pin.unlock") == value);
    CHECK(read_config(config_json(typed)).pin_unlock_min == minutes);
    // open for exactly that time, touched or not; then, and after a restart, the PIN is asked again
    PinPolicy rules = pin_policy(typed);
    rules.iterations = 10;
    PinGate timed(rules);
    CHECK(timed.set_pin("4821", Salt{}, 0) && timed.enter("4821", 1000) == PinResult::kOk);
    CHECK(!ask_pin_on_settings(true, timed.unlocked(1000 + minutes * 60000LL - 1)));
    CHECK(ask_pin_on_settings(true, timed.unlocked(1000 + minutes * 60000LL)));
    CHECK(timed.enter("4821", 0) == PinResult::kOk);
    PinGate restarted(rules);
    restarted.restore(timed.record(), 0);
    CHECK(ask_pin_on_settings(true, restarted.unlocked(0)));
  }
  CHECK(!ask_pin_on_settings(false, false));
  CHECK(console_line(typed, "set pin.attempts 5").action == ConsoleAction::kSave && typed.pin_attempts == 5);
  CHECK(console_line(typed, "set pin.lock 120").action == ConsoleAction::kSave && typed.pin_lock_s == 120);
  CHECK(console_line(typed, "set pin.unlock 2").action != ConsoleAction::kSave && console_line(typed, "set pin.unlock x").action != ConsoleAction::kSave);
  CHECK(console_line(typed, "set pin.attempts 0").action != ConsoleAction::kSave && console_line(typed, "set pin.attempts 11").action != ConsoleAction::kSave);
  CHECK(console_line(typed, "set pin.lock 3601").action != ConsoleAction::kSave);

  // a gate given those figures ends the session at its time and locks as set
  PinPolicy policy = pin_policy(changed);
  policy.iterations = 10;
  PinGate gate;
  gate.set_policy(policy);
  Salt salt{};
  CHECK(gate.set_pin("4821", salt, 0));
  CHECK(gate.enter("4821", 1000) == PinResult::kOk && gate.unlocked(1000 + 59999) && !gate.unlocked(1000 + 60000));
  for (int i = 0; i < 4; ++i) CHECK(gate.enter("0000", 200000) == PinResult::kWrong);
  CHECK(gate.enter("0000", 200000) == PinResult::kLocked && gate.locked_for_ms(200000) == 30000);
  CHECK(gate.enter("4821", 200000 + 10000) == PinResult::kLocked);

  FINISH("order_log");
}
