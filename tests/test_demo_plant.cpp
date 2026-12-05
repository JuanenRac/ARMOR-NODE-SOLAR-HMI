// ARMOR-NODE-SOLAR-HMI host tests - the demonstration mode: every phase is read by the screen's own reader and looks the way its name says, and it is off by default.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include <set>
#include <string>

#include "check.hpp"
#include "demo_plant.hpp"
#include "panel_config.hpp"
#include "panel_console.hpp"
#include "screen_model.hpp"

using namespace armor::solarhmi;

namespace {
Snapshot at(std::uint32_t seconds) {
  Snapshot s;
  CHECK(demo::snapshot(seconds, s));
  CHECK(s.skipped == 0 && s.batteries.size() == 2 && s.inverters.size() == 2);
  return s;
}
bool has_level(const Snapshot& s, Level level) {
  for (const AlarmItem& item : alarms_of(s, Thresholds{}))
    if (item.level == level) return true;
  return false;
}
}  // namespace

int main() {
  for (std::uint32_t t = 0; t < 2 * demo::kCycleS; t += demo::kStepS) {
    const Snapshot s = at(t);
    CHECK(s.batteries[0].stack.size() == 4 && s.batteries[1].stack.size() == 3);
    for (const Battery& battery : s.batteries) CHECK(battery.example && battery.node == demo::kNode);
  }
  CHECK(demo::answer(10) != demo::answer(12));
  // two panel inputs on the first inverter, one on the second, and every way the house is fed
  CHECK(two_inputs(at(4).inverters[0]) && !two_inputs(at(4).inverters[1]) && at(4).inverters[0].output_priority == "sbu" && at(4).inverters[0].pv_today_wh);
  CHECK(std::string(supply_of(at(4).inverters[0])) == "solar" && std::string(supply_of(at(24).inverters[0])) == "grid" && std::string(supply_of(at(4).inverters[1])) == "grid");
  CHECK(std::string(supply_of(at(40).inverters[0])) == "solar_battery" && std::string(supply_of(at(80).inverters[0])) == "battery");
  // the modes are walked as an inverter reports them, bypass included; a finer word never changes the plain mode
  CHECK(says_bypass(at(24).inverters[0]) && !says_bypass(at(4).inverters[0]) && shown_mode(at(24).inverters[0]) == "bypass" && at(24).inverters[0].mode == "line");
  std::set<std::string> seen;
  for (std::uint32_t t = 0; t < static_cast<std::uint32_t>(demo::kCycleS); t += demo::kStepS) seen.insert(shown_mode(at(t).inverters[1]));
  CHECK(seen.size() == 12 && seen.count("bypass") == 1 && seen.count("fault") == 1 && seen.count("shutdown") == 1);
  CHECK(!output_current(at(70).inverters[1]).amps);   // output off in standby: no current is made up
  CHECK(*at(4).batteries[0].current_a > 0);                       // charging
  CHECK(!at(24).batteries[0].stack[0].cells_balancing.empty());   // balancing
  CHECK(*at(40).batteries[0].current_a < 0);                      // discharging
  CHECK(*at(64).batteries[0].current_a == 0);                     // resting
  CHECK(has_level(at(80), Level::kWarn) && !has_level(at(80), Level::kAlarm));
  CHECK(has_level(at(100), Level::kAlarm));
  CHECK(at(120).batteries[1].stale && !at(120).batteries[0].stale);
  CHECK(demo::link_at(120) == Link::kOnline && demo::link_at(132) == Link::kStale);

  for (const char* device : {"battery-1", "inverter-1"}) {
    History history;
    CHECK(read_history(demo::history_answer(device, 360, 1800000000000LL), history) == HistoryError::kNone);
    CHECK(history.points.size() == 96 && history.skipped == 0);
  }

  PanelConfig config;
  CHECK(!config.demo);   // off by default
  CHECK(console_line(config, "set demo on").action == ConsoleAction::kSave && config.demo);
  CHECK(read_config(config_json(config)).demo);
  CHECK(screen_value(config, "demo") == "on");
  CHECK(screen_set(config, "demo", "off") && !config.demo);
  CHECK(!read_config("{}").demo);
  FINISH("test_demo_plant");
}
