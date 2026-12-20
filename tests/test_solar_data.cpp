// ARMOR-NODE-SOLAR-HMI host tests - reading the server's answer: what is there, what is missing, what is refused.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <string>

#include "check.hpp"
#include "screen_model.hpp"
#include "solar_data.hpp"

using namespace armor::solarhmi;

namespace {
std::string battery_entry(const std::string& reading, const std::string& extra = "\"stale\":false,") {
  return "{\"node_id\":\"n\",\"device\":\"d\",\"kind\":\"battery\"," + extra + "\"reading\":" + reading + "}";
}
std::string answer(const std::string& devices, const std::string& totals = "{\"inverters\":0,\"batteries\":1,\"stale\":0}") {
  return "{\"devices\":[" + devices + "],\"totals\":" + totals + "}";
}
}  // namespace

// where the house is fed from: each rule of the contract, and the two panel inputs
static void test_current_and_mode() {
  Inverter unit;
  unit.mode = "line";
  unit.out_v = 230.0;
  unit.out_hz = 50.0;
  CHECK(!output_current(unit).amps && format_current(output_current(unit)) == "--");
  unit.out_va = 2300.0;
  unit.out_w = 2000.0;
  CHECK(format_current(output_current(unit)) == "\xE2\x89\x88 10.0 A");
  unit.out_a = 9.5;
  CHECK(format_current(output_current(unit)) == "9.5 A");
  unit.out_a.reset();
  unit.out_va = 0.0;
  CHECK(!output_current(unit).amps);   // watts but no apparent power
  unit.out_v = 0.0;
  CHECK(!output_current(unit).amps);
  CHECK(shown_mode(unit) == "line" && !says_bypass(unit));
  unit.reported_mode = "bypass";
  CHECK(shown_mode(unit) == "bypass" && says_bypass(unit));
  unit.stale = true;
  CHECK(!says_bypass(unit));
}

static void test_supply() {
  Inverter i;
  i.mode = "battery"; i.load_on = true; i.grid_v = 230; i.grid_hz = 50; i.out_v = 230; i.out_hz = 50; i.pv_w = 1500; i.battery_a = 5;
  const auto is = [](const Inverter& unit, const char* want) { return std::string(supply_of(unit)) == want; };
  CHECK(is(i, "solar") && !two_inputs(i) && *first_input_w(i) == 1500);
  i.battery_a = -9; CHECK(is(i, "solar_battery"));
  i.pv_w = 0; CHECK(is(i, "battery"));
  i.mode = "line"; CHECK(is(i, "grid"));
  i.load_on = false; CHECK(is(i, "off"));
  i.load_on = true; i.mode = "standby"; CHECK(is(i, "off"));
  i.mode = "fault"; CHECK(is(i, "unknown"));
  i.mode = "line"; i.stale = true; CHECK(is(i, "unknown"));
  i.stale = false; i.mode = "battery"; i.out_v = 10; CHECK(is(i, "off"));
  i.grid_v = 0; i.grid_hz = 0; i.out_v = 0; i.out_hz = 0; CHECK(is(i, "unknown") && !ac_figure(i, i.grid_v));
  i.pv_w = 900; i.pv2_v = 200; i.pv2_w = 300; CHECK(two_inputs(i) && *first_input_w(i) == 600);
}

// the view of the system: what the unit measures of the grid and the battery, a third panel input, and what it does not have read as missing (never a 0)
static void test_system_view_figures() {
  const std::string inverter = "{\"node_id\":\"n\",\"device\":\"g\",\"kind\":\"inverter\",\"stale\":false,\"reading\":{\"kind\":\"inverter\",\"mode\":\"line\",\"grid_v\":231,\"grid_hz\":50,"
      "\"out_v\":0,\"out_hz\":0,\"out_va\":0,\"out_w\":900,\"load_percent\":0,\"battery_v\":0,\"battery_a\":0,\"battery_percent\":0,\"pv_v\":300,\"pv_a\":3,\"pv_w\":900,"
      "\"heatsink_c\":40,\"grid_a\":3.9,\"grid_w\":-900,\"out_a\":1500,\"pv3_v\":120,\"pv3_a\":1,\"pv3_w\":120,\"pv_a_source\":\"calculated\","
      "\"not_reported\":[\"battery_v\",\"battery_a\",\"battery_percent\",\"out_v\",\"out_hz\",\"load_percent\",\"serial\"]}}";
  Snapshot snapshot;
  CHECK(read_snapshot(answer(inverter, "{\"inverters\":1,\"batteries\":0,\"stale\":0,\"grid_w\":-900}"), snapshot) == ReadError::kNone && snapshot.inverters.size() == 1);
  const Inverter& i = snapshot.inverters.front();
  CHECK(i.grid_a && *i.grid_a == 3.9 && i.grid_w && *i.grid_w == -900 && i.pv3_v && *i.pv3_w == 120 && i.pv_a_calculated);
  CHECK(i.out_a && *i.out_a == 1500);   // up to the limit of the contract (2000 A)
  CHECK(!i.battery_v && !i.battery_a && !i.battery_percent && !i.out_v && !i.out_hz && !i.load_percent && i.out_w);   // not reported: missing, so "--"
  CHECK(i.not_reported.size() == 6);   // a name that is not a required number is ignored
  CHECK(!inverter_battery_w(i) && format_percent(i.battery_percent) == "--");
  CHECK(snapshot.totals.grid_w && *snapshot.totals.grid_w == -900);
  CHECK(i.grid_direction.empty());   // an inverter that does not say it
  {
    // the way the node says the power goes: taken only with its figure, and only one of the three words
    std::string told = inverter;
    told.replace(told.find("\"grid_w\":-900,"), 14, "\"grid_w\":-900,\"grid_direction\":\"export\",");
    Snapshot with;
    CHECK(read_snapshot(answer(told, "{\"inverters\":1,\"batteries\":0,\"stale\":0}"), with) == ReadError::kNone && with.inverters.front().grid_direction == "export");
    std::string odd = inverter;
    odd.replace(odd.find("\"grid_w\":-900,"), 14, "\"grid_w\":-900,\"grid_direction\":\"sideways\",");
    Snapshot other;
    CHECK(read_snapshot(answer(odd, "{\"inverters\":1,\"batteries\":0,\"stale\":0}"), other) == ReadError::kNone && other.inverters.front().grid_direction.empty());
  }
  const std::string battery = battery_entry("{\"kind\":\"battery\",\"modules\":1,\"mix_notes\":[\"master_older\",\"colour\"],\"stack\":[{\"n\":1,\"present\":true,"
      "\"temperature_low_c\":21,\"temperature_high_c\":23,\"temperature_sensors\":[{\"kind\":\"bms\",\"c\":24},{\"kind\":\"cells\",\"label\":\"1-5\",\"c\":21,\"state\":\"High\"},{\"kind\":\"air\",\"c\":20}],"
      "\"hardware\":{\"source\":\"deduced_serial\",\"year\":2022,\"plant\":\"P\",\"revision\":\"C2\",\"part\":\"STM32F107VCT6\",\"cells_series\":15}}]}");
  CHECK(read_snapshot(answer(battery), snapshot) == ReadError::kNone && snapshot.batteries.size() == 1);
  const Battery& b = snapshot.batteries.front();
  CHECK(b.mix_notes.size() == 1 && b.mix_notes[0] == "master_older");
  const Module& m = b.stack.front();
  CHECK(m.sensors.size() == 2 && m.sensors[0].kind == "bms" && m.sensors[1].label == "1-5" && m.sensors[1].state == "High" && sensor_key(m.sensors[1]) == "sensor_cells");
  CHECK(m.temperature_low_c && *m.temperature_low_c == 21 && m.temperature_high_c && *m.temperature_high_c == 23);
  CHECK(m.hardware.known && m.hardware.year == 2022 && m.hardware.part == "STM32F107VCT6" && m.hardware.revision == "C2" && m.hardware.cells_series == 15);
}

int main() {
  test_system_view_figures();
  test_supply();
  test_current_and_mode();
  Snapshot snapshot;

  CHECK(read_snapshot("", snapshot) == ReadError::kNotJson);
  CHECK(read_snapshot("{", snapshot) == ReadError::kNotJson);
  CHECK(read_snapshot("[]", snapshot) == ReadError::kShape);
  CHECK(read_snapshot("{\"devices\":[]}", snapshot) == ReadError::kShape);
  CHECK(read_snapshot("{\"devices\":{},\"totals\":{}}", snapshot) == ReadError::kShape);
  CHECK(read_snapshot(std::string(70000, ' '), snapshot) == ReadError::kTooBig);

  CHECK(read_snapshot(answer(""), snapshot) == ReadError::kNone);
  CHECK(snapshot.batteries.empty() && snapshot.inverters.empty() && snapshot.skipped == 0);

  // what the server says is missing for a wall panel to order: only the PIN of its account is told apart
  CHECK(read_snapshot("{\"devices\":[],\"totals\":{\"inverters\":0,\"batteries\":0,\"stale\":0},\"battery_ops\":{\"enabled\":true,\"may\":false,\"missing\":[\"pin_not_set\"]}}", snapshot) == ReadError::kNone);
  CHECK(snapshot.orders_enabled && !snapshot.orders_may && snapshot.orders_no_pin);
  Snapshot other;
  CHECK(read_snapshot("{\"devices\":[],\"totals\":{\"inverters\":0,\"batteries\":0,\"stale\":0},\"battery_ops\":{\"enabled\":true,\"may\":false,\"missing\":[\"panel_account_only\"]}}", other) == ReadError::kNone);
  CHECK(!other.orders_may && !other.orders_no_pin);

  // the port and the serial number of a module, given to a screen that may order: an order then asks only for the PIN
  armor::json::Value told;
  CHECK(armor::json::parse("{\"n\":1,\"console_port\":3,\"serial\":\"PPTBH0123\"}", told));
  const Module module = detail::module_of(told);
  CHECK(module.console_port == 3 && module.serial == "PPTBH0123");
  armor::json::Value odd;
  CHECK(armor::json::parse("{\"n\":1,\"console_port\":11}", odd));
  CHECK(detail::module_of(odd).console_port == 0 && detail::module_of(odd).serial.empty());
  // its own version and its chip, for its label: soft_version first, else main_soft_version; a value too long for a label is left out
  armor::json::Value versions;
  CHECK(armor::json::parse("{\"n\":1,\"soft_version\":\"V2.8\",\"main_soft_version\":\"B68.8.0.0\",\"chip\":\"older\"}", versions));
  CHECK(detail::module_of(versions).firmware == "V2.8" && detail::module_of(versions).chip == "older");
  CHECK(armor::json::parse("{\"n\":1,\"main_soft_version\":\"B68.8.0.0\",\"chip\":\"0123456789012345678901234\"}", versions));
  CHECK(detail::module_of(versions).firmware == "B68.8.0.0" && detail::module_of(versions).chip.empty());

  // the number of cells the BMS balances: a count in its range, and nothing when it is missing, negative or beyond what a stack has
  CHECK(read_snapshot(answer(battery_entry("{\"balancing\":3}")), snapshot) == ReadError::kNone);
  CHECK(snapshot.batteries.size() == 1 && snapshot.batteries[0].balancing && *snapshot.batteries[0].balancing == 3);
  CHECK(read_snapshot(answer(battery_entry("{\"balancing\":0}")), snapshot) == ReadError::kNone && snapshot.batteries[0].balancing && *snapshot.batteries[0].balancing == 0);
  CHECK(read_snapshot(answer(battery_entry("{\"soc_percent\":50}")), snapshot) == ReadError::kNone && !snapshot.batteries[0].balancing.has_value());
  CHECK(read_snapshot(answer(battery_entry("{\"balancing\":-1}")), snapshot) == ReadError::kNone && !snapshot.batteries[0].balancing.has_value());
  CHECK(read_snapshot(answer(battery_entry("{\"balancing\":513}")), snapshot) == ReadError::kNone && !snapshot.batteries[0].balancing.has_value());
  CHECK(read_snapshot(answer(battery_entry("{\"balancing\":\"3\"}")), snapshot) == ReadError::kNone && !snapshot.batteries[0].balancing.has_value());
  CHECK(snapshot.totals.batteries == 1);
  CHECK(!snapshot.totals.soc_percent.has_value());   // missing is missing, not zero

  CHECK(read_snapshot(answer("", "{\"soc_percent\":null,\"battery_w\":-120,\"pv_w\":\"12\"}"), snapshot) == ReadError::kNone);
  CHECK(!snapshot.totals.soc_percent.has_value());
  CHECK(!snapshot.totals.pv_w.has_value());
  CHECK(snapshot.totals.battery_w.has_value() && *snapshot.totals.battery_w == -120);

  const std::string reading =
      "{\"soc_percent\":88,\"voltage_v\":49.87,\"current_a\":-2.5,\"alarm\":true,\"unknown_field\":1,"
      "\"stack\":[{\"n\":1,\"present\":true,\"soc_percent\":130,\"cells_v\":[3.30,3.31,3.32]},{\"n\":2,\"present\":false},7,"
      "{\"n\":3,\"present\":true,\"cells_v\":[3.30,\"x\",3.32]},{\"n\":4,\"present\":true,\"cells_v\":[3.30,12]}]}";
  CHECK(read_snapshot(answer(battery_entry(reading)), snapshot) == ReadError::kNone);
  CHECK(snapshot.batteries.size() == 1);
  const Battery& battery = snapshot.batteries.front();
  CHECK(battery.node == "n" && battery.device == "d" && !battery.stale && !battery.example && battery.alarm && !battery.protecting);
  CHECK(battery.soc_percent && *battery.soc_percent == 88);
  CHECK(battery.stack.size() == 4);
  CHECK(!battery.stack[0].soc_percent.has_value());   // 130 % is not a state of charge
  CHECK(battery.stack[0].cells_v.size() == 3);
  CHECK(!battery.stack[1].present);
  CHECK(battery.stack[2].cells_v.empty());            // one bad cell drops the list: positions are cell numbers
  CHECK(battery.stack[3].cells_v.empty());

  // what does not say it is fresh is not taken as fresh
  CHECK(read_snapshot(answer(battery_entry("{}", "")), snapshot) == ReadError::kNone);
  CHECK(snapshot.batteries.size() == 1 && snapshot.batteries.front().stale);

  // entries that cannot be read are counted, and the others stay
  CHECK(read_snapshot(answer("{\"kind\":\"battery\"},{\"node_id\":\"n\",\"device\":\"d\",\"kind\":\"toaster\",\"reading\":{}},5," + battery_entry("{}")), snapshot) == ReadError::kNone);
  CHECK(snapshot.batteries.size() == 1 && snapshot.skipped == 3);

  std::string many;
  for (int i = 0; i < 35; ++i) many += (i ? "," : "") + battery_entry("{}");
  CHECK(read_snapshot(answer(many), snapshot) == ReadError::kNone);
  CHECK(snapshot.batteries.size() == kMaxDevices && snapshot.skipped == 35 - kMaxDevices);

  std::string modules = "{\"stack\":[";
  for (int i = 0; i < 20; ++i) modules += std::string(i ? "," : "") + "{\"present\":true}";
  modules += "]}";
  CHECK(read_snapshot(answer(battery_entry(modules)), snapshot) == ReadError::kNone);
  CHECK(snapshot.batteries.front().stack.size() == kMaxModules);

  const std::string inverter =
      "{\"node_id\":\"n\",\"device\":\"i\",\"kind\":\"inverter\",\"stale\":false,\"example\":true,"
      "\"reading\":{\"mode\":\"line\",\"grid_v\":231,\"pv_w\":-4,\"out_w\":500,\"warnings\":[\"fan\",3]}}";
  CHECK(read_snapshot(answer(inverter), snapshot) == ReadError::kNone);
  CHECK(snapshot.inverters.size() == 1);
  const Inverter& unit = snapshot.inverters.front();
  CHECK(unit.mode == "line" && unit.example && !unit.stale);
  CHECK(unit.grid_v && *unit.grid_v == 231);
  CHECK(!unit.pv_w.has_value());
  CHECK(unit.warnings.size() == 1 && unit.warnings.front() == "fan");

  // a failed read leaves nothing of the previous one behind
  CHECK(read_snapshot("nonsense", snapshot) == ReadError::kNotJson);
  CHECK(snapshot.inverters.empty() && snapshot.batteries.empty());

  // the maker and the states: only what is well formed is taken
  const std::string states =
      "{\"node_id\":\"a\",\"device\":\"b\",\"kind\":\"battery\",\"stale\":false,\"reading\":{\"manufacturer\":\"Daly\",\"manufacturer_source\":\"deduced\",\"stack\":[{\"n\":1,\"present\":true,"
      "\"flags\":[{\"column\":\"voltage\",\"word\":\"UV\",\"cell\":2},{\"column\":\"\",\"word\":\"x\"},7],\"cells_unread\":[1,99,-1],\"left_out\":[\"current\",4]}]}}";
  CHECK(read_snapshot(answer(states), snapshot) == ReadError::kNone);
  CHECK(snapshot.batteries.size() == 1);
  const Battery& said = snapshot.batteries.front();
  CHECK(said.maker.name == "Daly" && said.maker.deduced);
  CHECK(said.stack.size() == 1 && said.stack[0].states.size() == 1 && said.stack[0].states[0].cell == 2);
  CHECK(said.stack[0].cells_unread.size() == 1 && said.stack[0].left_out.size() == 1);
  CHECK(!said.stack[0].balancing_known && said.stack[0].cells_balancing.empty());   // the module did not say which cells
  {
    const std::string balancing =
        "{\"node_id\":\"a\",\"device\":\"b\",\"kind\":\"battery\",\"stale\":false,\"reading\":{\"stack\":[{\"n\":1,\"present\":true,\"cells_balancing\":[0,3,99,-1]},{\"n\":2,\"present\":true,\"cells_balancing\":[]}]}}";
    Snapshot snap;
    CHECK(read_snapshot(answer(balancing), snap) == ReadError::kNone && snap.batteries.size() == 1 && snap.batteries[0].stack.size() == 2);
    CHECK(snap.batteries[0].stack[0].balancing_known && snap.batteries[0].stack[0].cells_balancing.size() == 2 && snap.batteries[0].stack[0].cells_balancing[1] == 3);
    CHECK(snap.batteries[0].stack[1].balancing_known && snap.batteries[0].stack[1].cells_balancing.empty());   // none, said
  }

  {
    Snapshot counted;
    CHECK(read_snapshot("{\"devices\":[{\"node_id\":\"a\",\"device\":\"i\",\"kind\":\"inverter\",\"stale\":false,\"reading\":{\"pv_energy_total_wh\":5000,\"energy\":{\"pv_today_wh\":1200,\"load_total_wh\":-1}}},"
                        "{\"node_id\":\"a\",\"device\":\"b\",\"kind\":\"battery\",\"stale\":false,\"reading\":{\"bms_system\":{\"health_percent\":97}}}],\"totals\":{}}",
                        counted) == ReadError::kNone);
    CHECK(counted.inverters.size() == 1 && counted.batteries.size() == 1);
    if (counted.inverters.size() == 1 && counted.batteries.size() == 1) {
      const Inverter& inverter = counted.inverters[0];
      CHECK(inverter.pv_today_wh && *inverter.pv_today_wh == 1200 && inverter.pv_total_wh && *inverter.pv_total_wh == 5000);
      CHECK(!inverter.load_total_wh && !inverter.load_today_wh);
      CHECK(counted.batteries[0].stack_health_percent && *counted.batteries[0].stack_health_percent == 97);
    }
  }
  // the facts the detail page of a battery gives (the fields a wall screen is sent besides the cells)
  {
    Snapshot detail;
    const std::string reading =
        R"({"stack":[{"n":1,"present":true,"model":"US5000","state":"Charge","capacity_ah":48.5,"full_capacity_ah":74,"cycles":312,"health_percent":96,)"
        R"("temperatures_c":[21.5,22,23.25],"counters":{"bat_ov_times":0,"coc_times":2,"charge_cnt":4180,"bad":-1,"huge":99999999999}},)"
        R"({"n":2,"present":true,"model":"","cycles":-4,"health_percent":150,"capacity_ah":-1,"temperatures_c":[21,500],"state":"a state that is much too long to be one"},)"
        R"({"n":3,"present":true}]})";
    CHECK(read_snapshot(answer(battery_entry(reading)), detail) == ReadError::kNone && detail.batteries.size() == 1 && detail.batteries[0].stack.size() == 3);
    if (detail.batteries.size() == 1 && detail.batteries[0].stack.size() == 3) {
      const Module& full = detail.batteries[0].stack[0];
      CHECK(full.model == "US5000" && full.state == "Charge");
      CHECK(full.capacity_ah && *full.capacity_ah == 48.5 && full.full_capacity_ah && *full.full_capacity_ah == 74);
      CHECK(full.cycles && *full.cycles == 312 && full.health_percent && *full.health_percent == 96);
      CHECK(full.temperatures_c.size() == 3 && full.temperatures_c[2] == 23.25);
      // the counters keep the order the battery sent them; one below zero or above the contract is not there
      CHECK(full.counters.size() == 3 && full.counters[0].first == "bat_ov_times" && full.counters[0].second == 0 && full.counters[1].first == "coc_times" && full.counters[1].second == 2);
      CHECK(full.counters[2].first == "charge_cnt" && full.counters[2].second == 4180);
      // figures out of the contract, an empty model and a state too long are not there, and one bad temperature drops the list (the position is the sensor)
      const Module& odd = detail.batteries[0].stack[1];
      CHECK(odd.model.empty() && odd.state.empty() && !odd.cycles && !odd.health_percent && !odd.capacity_ah && odd.temperatures_c.empty());
      // a module that says nothing more says nothing more: nothing is made up
      const Module& plain = detail.batteries[0].stack[2];
      CHECK(plain.model.empty() && !plain.cycles && !plain.health_percent && plain.temperatures_c.empty() && plain.counters.empty());
    }
  }
  FINISH("solar_data");
}
