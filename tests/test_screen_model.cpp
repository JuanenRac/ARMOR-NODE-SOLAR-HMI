// ARMOR-NODE-SOLAR-HMI host tests - what the pages list: the alarms of each scenario of the simulator, how numbers are written, the bar of a cell, and the pins of the board.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <set>
#include <string>

#include "alarm_text.hpp"
#include "board_p4_jc1060.h"
#include "check.hpp"
#include "plant.hpp"
#include "screen_model.hpp"
#include "screen_text.hpp"

using namespace armor::solarhmi;

static std::vector<AlarmItem> alarms_in(sim::Scenario scenario) {
  Snapshot snapshot;
  CHECK(read_snapshot(sim::server_answer(scenario), snapshot) == ReadError::kNone);
  const std::vector<AlarmItem> out = alarms_of(snapshot, Thresholds{});
  for (const AlarmItem& item : out) CHECK(text::known_key(item.key));
  return out;
}

static bool has(const std::vector<AlarmItem>& items, const std::string& key, Level level) {
  for (const AlarmItem& item : items)
    if (key == item.key && item.level == level) return true;
  return false;
}

int main() {
  CHECK(alarms_in(sim::Scenario::kNormal).empty());

  const std::vector<AlarmItem> high = alarms_in(sim::Scenario::kCellHigh);
  CHECK(!high.empty());
  CHECK(high.front().level == Level::kAlarm);
  CHECK(has(high, "cell_high", Level::kAlarm));
  CHECK(high.front().module == 2 && high.front().cell == 7);
  CHECK(has(high, "spread_high", Level::kWarn));
  // the alarm says where, what with its limit, which node and for how long
  const AlarmItem& first = high.front();
  CHECK(!first.limit.empty() && node_of(first) + "/" + unit_of(first) == first.device);
  CHECK(alarm_where(first, "en") == unit_of(first) + " \xC2\xB7 Battery 2 \xC2\xB7 Cell 7");
  CHECK(alarm_what(first, "es").find("(límite 3.550 V)") != std::string::npos);
  CHECK(alarm_from(first, 720, "es") == "Nodo " + node_of(first) + " \xC2\xB7 desde hace 12 min");
  CHECK(alarm_from(first, -1, "en") == "Node " + node_of(first));
  AlarmClock clock;
  CHECK(clock.age_s(first, 0) == -1);
  clock.see(high, 1000);
  clock.see(high, 61000);
  CHECK(clock.age_s(first, 91000) == 90);
  clock.see({}, 100000);                   // gone for a while: the time is kept
  CHECK(clock.age_s(first, 100000) == 99);
  clock.see({}, 200000);                   // gone for more than a minute: forgotten
  CHECK(clock.age_s(first, 200000) == -1);
  CHECK(!has(high, "battery_alarm", Level::kAlarm));   // the cell already says what is wrong

  // the forget time is a setting: with ten minutes an alarm that is away for two keeps its time, with ten seconds it does not
  AlarmClock slow, quick;
  slow.see(high, 1000, 600000);
  quick.see(high, 1000, 10000);
  slow.see({}, 120000, 600000);
  quick.see({}, 120000, 10000);
  CHECK(slow.age_s(first, 120000) == 119 && quick.age_s(first, 120000) == -1);

  // the detail of an alarm, line by line: severity, node, equipment, battery, cell, problem, value, limit and time
  const std::vector<AlarmRow> rows = alarm_rows(first, 720, "en");
  const auto row_of = [&rows](const std::string& label) -> const AlarmRow* {
    for (const AlarmRow& row : rows)
      if (label == row.label) return &row;
    return nullptr;
  };
  CHECK(rows.size() == 9);
  CHECK(row_of("alarm_level") != nullptr && row_of("alarm_level")->value == "Alarm");
  CHECK(row_of("alarm_node_name") != nullptr && row_of("alarm_node_name")->value == node_of(first));
  CHECK(row_of("alarm_equipment") != nullptr && row_of("alarm_equipment")->value == unit_of(first));
  CHECK(row_of("module") != nullptr && row_of("module")->value == "2");
  CHECK(row_of("cell_one") != nullptr && row_of("cell_one")->value == "7");
  CHECK(row_of("alarm_what") != nullptr && row_of("alarm_what")->value == "Cell voltage too high");
  CHECK(row_of("alarm_value") != nullptr && row_of("alarm_value")->value == first.detail);
  CHECK(row_of("alarm_limit_name") != nullptr && row_of("alarm_limit_name")->value == "3.550 V");
  CHECK(row_of("alarm_seen_for") != nullptr && row_of("alarm_seen_for")->value == "12 min");
  CHECK(alarm_rows(first, -1, "es").back().value == "--");   // not known for how long
  CHECK(alarm_rows(first, 5, "ja").front().value == "警報");
  for (const AlarmRow& row : rows) CHECK(text::known_key(row.label));
  // an alarm of a whole device has no battery, cell, value or limit line
  const AlarmItem whole{Level::kAlarm, "inverter_fault", "solar-1/inv", 0, 0, ""};
  const std::vector<AlarmRow> whole_rows = alarm_rows(whole, 30, "en");
  CHECK(whole_rows.size() == 5 && whole_rows[1].value == "solar-1" && whole_rows[2].value == "inv");
  CHECK(alarm_rows({Level::kWarn, "device_old", "solar-1", 0, 0, ""}, 0, "en")[2].value == "--");   // a device without a unit name
  // the same alarm is told by its kind, equipment, battery and cell, never by its value
  AlarmItem later = first;
  later.detail = "9.999 V";
  CHECK(same_alarm(first, later));
  later.cell = first.cell + 1;
  CHECK(!same_alarm(first, later));
  later = first;
  later.key = "cell_low";
  CHECK(!same_alarm(first, later));

  CHECK(has(alarms_in(sim::Scenario::kLowCharge), "charge_low", Level::kWarn));

  const std::vector<AlarmItem> fault = alarms_in(sim::Scenario::kInverterFault);
  CHECK(has(fault, "inverter_fault", Level::kAlarm));
  CHECK(has(fault, "inverter_warning", Level::kWarn));

  const std::vector<AlarmItem> silent = alarms_in(sim::Scenario::kNodeSilent);
  CHECK(silent.size() == 2);
  CHECK(has(silent, "device_old", Level::kWarn));

  // the battery's own alarm is listed when nothing else says what is wrong; a battery that is missing is a warning
  Snapshot own;
  Battery battery;
  battery.node = "n";
  battery.device = "d";
  battery.alarm = true;
  Module gone;
  gone.n = 3;
  battery.stack.push_back(gone);
  own.batteries.push_back(battery);
  const std::vector<AlarmItem> items = alarms_of(own, Thresholds{});
  CHECK(has(items, "battery_alarm", Level::kAlarm));
  CHECK(has(items, "module_missing", Level::kWarn));
  CHECK(items.front().level == Level::kAlarm);

  const std::vector<AlarmItem> bms = alarms_in(sim::Scenario::kBmsFault);
  CHECK(!bms.empty() && bms.front().level == Level::kFault && std::string(bms.front().key) == "bms_fault");
  CHECK(bms.front().module == 3 && bms.front().cell == 4 && bms.front().detail == "0 V");
  CHECK(has(bms, "bms_protect", Level::kAlarm) && has(bms, "bms_notice", Level::kWarn) && has(bms, "left_out", Level::kWarn));
  CHECK(!has(bms, "cell_low", Level::kAlarm) && !has(bms, "spread_high", Level::kWarn) && !has(bms, "battery_alarm", Level::kAlarm));

  CHECK(maker_text(Maker{}, "deduced").empty());
  CHECK(maker_text(Maker{"Pylontech", false}, "deduced") == "Pylontech");
  CHECK(maker_text(Maker{"Daly", true}, "deducido") == "Daly (deducido)");
  Battery stack;
  stack.stack.resize(2);
  stack.stack[1].maker = Maker{"Pylontech", false};
  CHECK(stack_maker(stack).name == "Pylontech");

  CHECK(format_power(std::nullopt) == "--");
  CHECK(format_power(640.4) == "640 W");
  CHECK(format_power(1850.0) == "1.85 kW");
  CHECK(format_power(-2000.0) == "-2.00 kW");
  CHECK(format_percent(std::nullopt) == "--");
  CHECK(format_percent(76.0) == "76 %");
  CHECK(format_value(3.31, 3, "V") == "3.310 V");
  CHECK(format_value(std::nullopt, 1, "V") == "--");
  CHECK(cell_bar(2.0) == 0.0);
  CHECK(cell_bar(4.0) == 1.0);
  CHECK(cell_bar(3.25) > 0.49 && cell_bar(3.25) < 0.51);

  // the counters of a module, as Studio lists them: the console's words, the severe ones first, a severe one above zero raised
  CHECK(counter_label("bat_ov_times") == "Bat OV Times" && counter_label("coc_times") == "COC Times" && counter_label("charge_cnt") == "Charge Cnt" && counter_label("bmicerr_times") == "BMICERR Times");
  CHECK(counter_label("") == "" && counter_label("_x_") == "X" && counter_label("soh") == "Soh");
  CHECK(severe_counter("bat_ov_times") && severe_counter("system_error_times") && !severe_counter("charge_cnt") && !severe_counter(""));
  {
    const std::vector<CounterLine> lines = counter_lines({{"discharge_cnt", 7}, {"bat_uv_times", 2}, {"charge_cnt", 9}, {"coc_times", 0}});
    CHECK(lines.size() == 4);
    if (lines.size() == 4) {
      CHECK(lines[0].name == "bat_uv_times" && lines[0].severe && lines[0].raised && lines[0].value == 2);    // severe first, by name
      CHECK(lines[1].name == "coc_times" && lines[1].severe && !lines[1].raised);                           // severe but zero: not raised
      CHECK(lines[2].name == "charge_cnt" && !lines[2].severe && !lines[2].raised && lines[3].name == "discharge_cnt");
    }
    CHECK(counter_lines({}).empty());
  }
  // the detail of the made-up battery: the module that the electronics fail on has a raised counter
  {
    Snapshot snapshot;
    CHECK(read_snapshot(sim::server_answer(sim::Scenario::kBmsFault), snapshot) == ReadError::kNone && snapshot.batteries.size() == 1 && snapshot.batteries[0].stack.size() == 4);
    if (snapshot.batteries.size() == 1 && snapshot.batteries[0].stack.size() == 4) {
      const Module& bad = snapshot.batteries[0].stack[2];
      CHECK(bad.model == "US2000C" && bad.cycles && *bad.cycles == 326 && bad.health_percent && *bad.health_percent == 94 && bad.temperatures_c.size() == 3);
      bool raised = false;
      for (const CounterLine& line : counter_lines(bad.counters)) raised = raised || line.raised;
      CHECK(raised);
      raised = false;
      for (const CounterLine& line : counter_lines(snapshot.batteries[0].stack[0].counters)) raised = raised || line.raised;
      CHECK(!raised);
    }
  }

  // no pin of the board is used twice
  const int pins[] = {SOLAR_PIN_I2C_SDA,     SOLAR_PIN_I2C_SCL,     SOLAR_PIN_ETH_MDC,   SOLAR_PIN_ETH_MDIO,   SOLAR_PIN_ETH_PHY_RST, SOLAR_PIN_ETH_REF_CLK, SOLAR_PIN_ETH_TXD0,
                      SOLAR_PIN_ETH_TXD1,    SOLAR_PIN_ETH_TX_EN,   SOLAR_PIN_ETH_RXD0,  SOLAR_PIN_ETH_RXD1,   SOLAR_PIN_ETH_CRS_DV,  SOLAR_PIN_C6_CLK,      SOLAR_PIN_C6_CMD,
                      SOLAR_PIN_C6_D0,       SOLAR_PIN_C6_D1,       SOLAR_PIN_C6_D2,     SOLAR_PIN_C6_D3,      SOLAR_PIN_C6_RESET};
  std::set<int> used;
  for (const int pin : pins) {
    CHECK(pin >= 0 && pin <= 54);
    CHECK(used.insert(pin).second);
  }
  CHECK(format_number(-0.2, 0) == "0" && format_number(-0.004, 2) == "0.00" && format_number(-1.4, 0) == "-1");
  {   // a module almost empty is said by name, not only the group
    Module module;
    module.n = 2;
    module.present = true;
    module.soc_percent = 5;
    std::vector<AlarmItem> out;
    detail::add_module_alarms(out, "stack-1", module, Thresholds{});
    bool low = false;
    for (const AlarmItem& item : out) low = low || std::string(item.key) == "charge_low";
    CHECK(low);
  }
  FINISH("test_screen_model");
}
