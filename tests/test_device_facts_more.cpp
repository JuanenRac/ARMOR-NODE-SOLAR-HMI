// ARMOR-NODE-SOLAR-HMI host tests - the rows of a device's detail page for what the server tells besides the figures: the event a module last logged, the lists, the system a stack
// says of itself, the second panel input, the energy, the ratings and defaults, the battery management system of an inverter and its parallel units, and the limit of rows.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <string>
#include <string_view>

#include "../core/device_facts.hpp"
#include "check.hpp"

using namespace armor::solarhmi;

static std::string value_of(const Facts& list, std::string_view word) {
  for (const Fact& fact : list) if (fact.word == word) return fact.value;
  return "";
}

static int count_of(const Facts& list, std::string_view word) {
  int n = 0;
  for (const Fact& fact : list) if (fact.word == word) ++n;
  return n;
}

static armor::json::Value parsed(const std::string& text) {
  armor::json::Value v;
  CHECK(armor::json::parse(text, v));
  return v;
}

static void numbers_and_lists() {
  CHECK(facts::number_text(5) == "5" && facts::number_text(5.25) == "5.25" && facts::number_text(5.5) == "5.5" && facts::number_text(5.0004) == "5");
  const armor::json::Value v = parsed("{\"list\":[\"a\",2,2.5,true,\"\"],\"long\":\"" + std::string(70, 'x') + "\",\"flag\":false,\"on\":true,\"n\":3,\"obj\":{},\"huge\":7000000000000000}");
  CHECK(facts::list_of(v, "list") == "a, 2, 2.5");
  CHECK(facts::list_of(v, "n").empty() && facts::list_of(v, "missing").empty());
  CHECK(facts::text_of(v, "long").empty() && facts::text_of(v, "obj").empty() && facts::text_of(v, "huge").empty() && facts::text_of(v, "missing").empty());
  CHECK(facts::text_of(v, "flag") == "@value_off" && facts::text_of(v, "on") == "@value_on" && facts::text_of(v, "n", "A") == "3 A");
  CHECK(facts::joined({"a", "", "@value_on", "b"}) == "a   b" && facts::joined({}).empty());
  // a list that goes on and on is cut once it is past 200 characters
  std::string many = "{\"list\":[";
  for (int i = 0; i < 80; ++i) many += (i > 0 ? ",\"" : "\"") + std::string(8, 'a') + std::to_string(i) + "\"";
  many += "]}";
  const std::string cut = facts::list_of(parsed(many), "list");
  CHECK(cut.size() > 200 && cut.size() < 260);
  // a title with nothing under it is taken back
  Facts list;
  const std::size_t at = facts::section(list, "x_stack");
  facts::close_section(list, at);
  CHECK(list.empty());
  facts::section(list, "x_stack");
  facts::add(list, "modules", "3");
  facts::close_section(list, 1);
  CHECK(list.size() == 2);
}

static void module_that_logged_an_event() {
  const armor::json::Value module = parsed(
      "{\"serial\":\"S1\",\"chip\":\"newer\",\"soh_counts\":[1,2,3],"
      "\"hardware\":{\"year\":2019,\"plant\":\"A\",\"revision\":\"2\",\"board\":\"B\",\"part\":\"P\",\"cells_series\":15},"
      "\"last_event\":{\"time\":\"17-05-13\",\"voltage_v\":48.5,\"current_a\":-1,\"temperature_c\":25,\"percent\":80,\"base_state\":\"Charge\",\"voltage_state\":\"Normal\","
      "\"current_state\":\"Normal\",\"temperature_state\":\"Normal\",\"coulomb_state\":\"Full\",\"power_events\":\"0x2 PHV\",\"battery_events\":\"0x0\",\"system_fault\":\"0x0\"}}");
  const Facts list = facts::module_facts(module);
  CHECK(value_of(list, "x_serial") == "S1" && value_of(list, "x_chip") == "@x_chip_newer" && value_of(list, "x_soh_counts") == "1, 2, 3");
  CHECK(value_of(list, "x_hw_year") == "2019" && value_of(list, "x_hw_cells") == "15" && count_of(list, "x_hw") == 1);
  CHECK(count_of(list, "x_last_event") == 1 && value_of(list, "x_time") == "17-05-13");
  CHECK(value_of(list, "x_reading") == "48.5 V   -1 A   25 C   80 %");
  CHECK(value_of(list, "x_state") == "Charge   Normal   Normal   Normal   Full   0x2 PHV   0x0   0x0");
  // an event that says nothing leaves no title, a hardware block that is not an object is not read
  const Facts quiet = facts::module_facts(parsed("{\"last_event\":{},\"hardware\":3,\"chip\":\"zz9\"}"));
  CHECK(count_of(quiet, "x_last_event") == 0 && count_of(quiet, "x_hw") == 0 && value_of(quiet, "x_chip") == "zz9");
  // the day of a module and its log of events
  const armor::json::Value device = parsed(
      "{\"day_cells\":{\"modules\":[{\"n\":2,\"min\":{\"v\":3.1,\"cell\":4},\"max\":{\"v\":3.4},\"delta_v\":0.3},{\"n\":9}]},"
      "\"events\":[{\"n\":2,\"event\":{\"time\":\"t1\",\"base_state\":\"Idle\"}},{\"n\":5,\"event\":{\"time\":\"t2\"}},{\"n\":2}]}");
  Facts day;
  facts::add_module_day(day, device, 2);
  CHECK(value_of(day, "min") == "3.1 V   (5)" && value_of(day, "max") == "3.4 V" && value_of(day, "spread") == "0.3 V" && value_of(day, "x_time") == "t1   Idle");
  Facts nothing;
  facts::add_module_day(nothing, device, 7);
  CHECK(nothing.empty());
}

static void stack_that_says_its_system() {
  const armor::json::Value device = parsed("{\"registration\":{\"model\":\"pylontech-us2000\",\"protocol\":\"console\",\"connection\":\"rs485\"}}");
  const armor::json::Value reading = parsed(
      "{\"modules\":4,\"modules_absent\":1,\"cycles\":120,\"health_percent\":97,\"power_w\":-500,\"energy_kwh\":9.6,\"charge_mos\":1,\"discharge_mos\":1,"
      "\"bms_system\":{\"modules_present\":4,\"modules_total\":5,\"modules_sleep\":1,\"soc_percent\":80,\"health_percent\":95,\"remaining_ah\":160,\"full_capacity_ah\":200,"
      "\"charge_voltage_v\":53.2,\"charge_current_a\":50,\"discharge_voltage_v\":44,\"discharge_current_a\":60}}");
  const Facts list = facts::stack_facts(device, reading);
  CHECK(value_of(list, "x_declared_model") == "pylontech-us2000" && value_of(list, "x_protocol") == "console" && value_of(list, "x_connection") == "rs485");
  CHECK(value_of(list, "x_power") == "-500 W" && value_of(list, "stored_energy") == "9.6 kWh" && value_of(list, "x_absent") == "1" && count_of(list, "health") == 2);
  CHECK(count_of(list, "x_bms_system") == 1 && value_of(list, "x_asleep") == "1" && value_of(list, "capacity") == "160 Ah   200 Ah");
  CHECK(value_of(list, "x_charge_limit") == "53.2 V   50 A" && value_of(list, "x_discharge_limit") == "44 V   60 A" && value_of(list, "soc") == "80 %");
  // a system block that is not an object, or is empty
  CHECK(count_of(facts::stack_facts(device, parsed("{\"modules\":2,\"bms_system\":[1]}")), "x_bms_system") == 0);
  CHECK(count_of(facts::stack_facts(device, parsed("{\"modules\":2,\"bms_system\":{}}")), "x_bms_system") == 0);
  CHECK(facts::stack_facts(parsed("{}"), parsed("{}")).empty());
}

static std::string full_inverter() {
  return "{\"firmware\":\"00072.40\",\"serial\":\"SN1\",\"grid_v\":230,\"grid_hz\":50,\"out_v\":230,\"out_hz\":50,\"out_va\":500,\"out_w\":400,\"load_percent\":10,"
         "\"pv_v\":300,\"pv_a\":2.5,\"pv_w\":1150,\"pv2_v\":280,\"pv2_a\":1.5,\"pv2_w\":400,\"battery_v\":52,\"battery_a\":3,\"battery_percent\":80,\"bus_v\":380,\"heatsink_c\":40,"
         "\"ac_charging\":true,\"pv_charging\":false,\"load_on\":true,\"total_out_w\":800,\"total_out_va\":900,\"total_load_percent\":20,\"total_charging_a\":10,\"clamped\":[\"out_va\"],"
         "\"energy\":{\"pv_today_wh\":1200,\"pv_month_wh\":-5,\"pv_year_wh\":7000000000000000,\"pv_total_wh\":5000000,\"load_today_wh\":300,\"day\":\"2026\"},"
         "\"ratings\":{\"grid_rating_v\":230,\"out_rating_v\":230,\"out_rating_hz\":50,\"out_rating_va\":5000,\"out_rating_w\":5000,\"battery_rating_v\":48,\"battery_recharge_v\":44,"
         "\"battery_under_v\":42,\"battery_bulk_v\":56,\"battery_float_v\":54,\"max_charge_a\":80,\"max_ac_charge_a\":60,\"battery_type\":\"user\",\"input_range\":\"appliance\","
         "\"output_priority\":\"sbu\",\"charger_priority\":\"something_new\"},"
         "\"defaults\":{\"max_charge_a\":60,\"output_priority\":\"utility_first\",\"charger_priority\":\"solar_only\"},"
         "\"options_on\":[\"a\"],\"options_off\":[\"b\"],\"charge_current_options_a\":[10,20,30],\"ac_charge_current_options_a\":[10],"
         "\"bms\":{\"connected\":true,\"soc_percent\":80,\"force_charge\":false,\"stop_discharge\":false,\"stop_charge\":true,\"bulk_v\":56,\"float_v\":54,\"cutoff_v\":44,\"max_charge_a\":50,\"max_discharge_a\":60},"
         "\"units\":[{\"unit\":\"2\",\"serial\":\"U2\",\"mode\":\"line\",\"fault_code\":0,\"grid_v\":229,\"out_v\":230,\"out_va\":300,\"out_w\":250,\"load_percent\":8,"
         "\"battery_v\":52,\"battery_percent\":80,\"charging_a\":5,\"pv_v\":200},{\"unit\":\"3\"}]}";
}

static void inverter_with_everything() {
  const armor::json::Value device = parsed("{\"registration\":{\"model\":\"voltronic\"}}");
  const Facts list = facts::inverter_facts(device, parsed(full_inverter()));
  CHECK(value_of(list, "x_declared_model") == "voltronic" && value_of(list, "x_firmware") == "00072.40" && value_of(list, "x_serial") == "SN1");
  // two panel inputs: the sum apart from the first one's volts and amps
  CHECK(value_of(list, "pv") == "300 V   2.5 A" && value_of(list, "pv_total") == "1150 W" && value_of(list, "x_pv2") == "280 V   1.5 A   400 W");
  CHECK(value_of(list, "x_ac_charging") == "@value_on" && value_of(list, "x_pv_charging") == "@value_off" && value_of(list, "x_parallel_total") == "800 W   900 VA   20 %   10 A");
  CHECK(value_of(list, "x_clamped") == "@output" && value_of(list, "x_bus") == "380 V");
  CHECK(facts::known_value("flooded", {"flooded", "user"}, "@bt_") == "@bt_flooded" && facts::known_value("LiFePO4", {"flooded", "user"}, "@bt_") == "LiFePO4");
  CHECK(facts::figure_word("load_percent") == "@load_percent" && facts::figure_word("pv2_w") == "@pv" && facts::figure_word("something") == "something");
  // the energy: today and the total are told; a negative month and a year beyond any sense are not
  CHECK(count_of(list, "x_energy") == 1 && count_of(list, "solar_power") == 2 && count_of(list, "load_power") == 1 && value_of(list, "solar_power") == "1.2 kWh" && value_of(list, "x_day") == "2026");
  // the ratings and the defaults, with the priorities that the screen knows by their words
  CHECK(count_of(list, "x_ratings") == 1 && count_of(list, "x_defaults") == 1 && value_of(list, "x_output_priority") == "@opri_sbu" && value_of(list, "x_charger_priority") == "something_new");
  CHECK(value_of(list, "x_battery_type") == "@bt_user" && value_of(list, "x_input_range") == "@ir_appliance" && value_of(list, "x_max_ac_charge") == "60 A" && value_of(list, "output") == "230 V   50 Hz   500 VA   400 W");
  // the options
  CHECK(value_of(list, "value_on") == "a" && value_of(list, "value_off") == "b" && value_of(list, "x_charge_choices") == "10, 20, 30" && value_of(list, "x_ac_charge_choices") == "10");
  // the battery management system the inverter talks to
  CHECK(count_of(list, "x_inverter_bms") == 1 && value_of(list, "x_connected") == "@value_on" && value_of(list, "x_stop_charge") == "@value_on" && value_of(list, "x_force_charge") == "@value_off");
  CHECK(value_of(list, "x_under_v") == "42 V" && value_of(list, "x_max_discharge") == "60 A");
  // the parallel units, each one with its own title; one that says nothing is taken back
  CHECK(count_of(list, "x_unit") == 1 && value_of(list, "x_mode") == "@mode_line" && value_of(list, "x_fault_code") == "0");
  for (const Fact& fact : list) if (fact.word == "x_unit") CHECK(fact.suffix == "2");
  CHECK(!list.empty() && !list.back().value.empty());
  // blocks that are of the wrong type are not read
  const Facts odd = facts::inverter_facts(device, parsed("{\"energy\":5,\"ratings\":[1],\"bms\":\"x\",\"units\":{}}"));
  CHECK(odd.size() == 2 && count_of(odd, "x_energy") == 0 && count_of(odd, "x_ratings") == 0 && count_of(odd, "x_inverter_bms") == 0 && count_of(odd, "x_unit") == 0);
}

static void rows_are_limited() {
  std::string units = "{\"grid_v\":230,\"units\":[";
  for (int i = 0; i < 80; ++i) units += std::string(i > 0 ? "," : "") + "{\"unit\":\"" + std::to_string(i) + "\",\"serial\":\"S" + std::to_string(i) + "\",\"mode\":\"line\",\"grid_v\":230,\"pv_v\":100}";
  units += "]}";
  const Facts list = facts::inverter_facts(parsed("{}"), parsed(units));
  CHECK(list.size() <= kMaxFacts && list.size() > 100);
  CHECK(!list.back().value.empty());
}

int main() {
  numbers_and_lists();
  module_that_logged_an_event();
  stack_that_says_its_system();
  inverter_with_everything();
  rows_are_limited();
  FINISH("test_device_facts_more");
}
