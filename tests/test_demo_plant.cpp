// ARMOR-NODE-SOLAR-HMI host tests - the demonstration mode: every phase is read by the screen's own reader and looks the way its name says, and it is off by default.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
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
  CHECK(s.skipped == 0 && s.batteries.size() == 4 && s.inverters.size() == 3);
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
    CHECK(s.batteries[0].stack.size() == 4 && s.batteries[1].stack.size() == 3 && s.batteries[2].stack.size() == 2 && s.batteries[3].stack.size() == 1);
    for (const Battery& battery : s.batteries) CHECK(battery.example && (battery.node == demo::kNode || battery.node == demo::kSecondNode));
    CHECK(s.batteries[3].node == demo::kSecondNode && s.inverters[2].node == demo::kSecondNode);
    // the way the power goes at the grid always agrees with the figure, with the node's idle threshold
    for (const Inverter& inverter : s.inverters) {
      CHECK(inverter.grid_w && !inverter.grid_direction.empty());
      if (inverter.grid_w) CHECK(inverter.grid_direction == (*inverter.grid_w > demo::kGridIdleW ? "import" : *inverter.grid_w < -demo::kGridIdleW ? "export" : "idle"));
    }
  }
  // an UP2500 with its own chip, a JK pack of 16 cells, a Growatt, and a second node out of reach while the batteries rest
  CHECK(at(4).batteries[2].stack[0].cells_v.size() == 15 && at(4).batteries[3].stack[0].cells_v.size() == 16);
  CHECK(at(4).inverters[2].maker.name == "Growatt" && !at(4).inverters[2].stale && at(64).inverters[2].stale && at(64).batteries[3].stale && !at(4).batteries[3].stale);
  std::set<std::string> directions;
  for (std::uint32_t t = 0; t < static_cast<std::uint32_t>(demo::kCycleS); t += demo::kStepS) directions.insert(at(t).inverters[2].grid_direction);
  CHECK(directions.count("import") == 1 && directions.count("export") == 1 && directions.count("idle") == 1);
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

  // the Pylontech modules say a serial number, a version and a chip, so that the labels of the web page can be tried; the JK says none
  const Snapshot labels = at(0);
  CHECK(labels.batteries[0].stack[1].serial == "DEMO01E20C3002" && labels.batteries[0].stack[1].firmware == "V2.8" && labels.batteries[0].stack[1].chip == "N32G455VEL7");
  CHECK(labels.batteries[2].stack[0].chip == "STM32F107" && labels.batteries[2].stack[0].console_port == 3);
  CHECK(labels.batteries[3].stack[0].serial.empty() && labels.batteries[3].stack[0].chip.empty());

  // the battery notices of the made-up server: none while all is well, a known one in the warning phase, a new one on a module as well in the alarm phase
  {
    Notices quiet, warning, alarm;
    CHECK(read_notices(demo::notices_answer(10), quiet) == NoticesError::kNone && quiet.known && quiet.list.empty() && quiet.count == 0);
    CHECK(read_notices(demo::notices_answer(80), warning) == NoticesError::kNone && warning.list.size() == 1 && warning.list[0].quiet == NoticeQuiet::kKnown && notices_new(warning) == 0);
    CHECK(read_notices(demo::notices_answer(100), alarm) == NoticesError::kNone && alarm.list.size() == 2 && alarm.count == 2);
    CHECK(alarm.list[0].quiet == NoticeQuiet::kNew && alarm.list[0].module == 2 && alarm.list[0].equipment == std::string(demo::kNode) + "/battery-1" && notices_new(alarm) == 1);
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
