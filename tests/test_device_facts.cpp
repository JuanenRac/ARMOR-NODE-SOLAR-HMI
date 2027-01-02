// ARMOR-NODE-SOLAR-HMI host tests - everything the server tells of one device becomes rows of its detail page, and nothing it does not tell does.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <string>

#include "../core/screen_text.hpp"
#include "../core/solar_data.hpp"
#include "../simulator/plant.hpp"
#include "check.hpp"

using namespace armor::solarhmi;

static std::string value_of(const Facts& facts, std::string_view word) {
  for (const Fact& fact : facts)
    if (fact.word == word) return fact.value;
  return "";
}

// Every row has its words in the table, and no row but a title is empty.
static void check_words(const Facts& facts) {
  for (const Fact& fact : facts) {
    CHECK(text::known_key(fact.word));
    if (!fact.suffix.empty() && fact.suffix.front() == '@') CHECK(text::known_key(std::string_view(fact.suffix).substr(1)));
    if (!fact.value.empty() && fact.value.front() == '@') CHECK(text::known_key(std::string_view(fact.value).substr(1)));
  }
  CHECK(facts.empty() || !facts.back().value.empty());   // no title with nothing under it
}

int main() {
  Snapshot snapshot;
  CHECK(read_snapshot(sim::server_answer(sim::Scenario::kNormal), snapshot) == ReadError::kNone);
  CHECK(snapshot.batteries.size() == 1 && snapshot.inverters.size() == 1);
  const Battery& battery = snapshot.batteries[0];
  const Module& module = battery.stack[2];
  CHECK(value_of(module.facts, "x_serial") == "SIM0000000000001");
  CHECK(value_of(module.facts, "x_firmware") == "V1.3" && value_of(module.facts, "x_main_firmware") == "B66.6.0");
  CHECK(value_of(module.facts, "x_board_version") == "V10R04" && value_of(module.facts, "x_max_charge") == "50 A");
  CHECK(!value_of(module.facts, "x_time").empty());   // its event
  CHECK(!value_of(module.facts, "spread").empty());   // the day of its cells
  CHECK(battery.stack[1].soh_abnormal.empty());
  Snapshot faulty;
  CHECK(read_snapshot(sim::server_answer(sim::Scenario::kBmsFault), faulty) == ReadError::kNone);
  CHECK(faulty.batteries[0].stack[1].soh_abnormal.size() == 1 && faulty.batteries[0].stack[1].soh_abnormal[0] == 6);
  CHECK(value_of(battery.facts, "x_declared_model") == "pylontech-us2000");
  check_words(module.facts);
  check_words(battery.facts);
  const Inverter& inverter = snapshot.inverters[0];
  CHECK(value_of(inverter.facts, "x_firmware") == "00072.40");
  CHECK(value_of(inverter.facts, "x_battery_type") == "@bt_user");
  CHECK(value_of(inverter.facts, "x_serial").empty());   // not sent: no row
  CHECK(inverter.out_v && inverter.pv_v && inverter.grid_hz);
  check_words(inverter.facts);

  // nothing sent, nothing shown; wrong types are left out
  armor::json::Value empty;
  CHECK(armor::json::parse("{\"serial\":[1],\"board\":7000000000000000,\"chip\":{}}", empty));
  CHECK(facts::module_facts(empty).empty());
  CHECK(facts::inverter_facts(empty, empty).empty());

  // the chip is shown by its name, from the word of the message; a word the screen does not know is shown as it came
  for (const char* word : {"older", "newer", "tm4c123", "unknown"}) {
    armor::json::Value module;
    CHECK(armor::json::parse(std::string("{\"chip\":\"") + word + "\"}", module));
    const Facts chip = facts::module_facts(module);
    CHECK(value_of(chip, "x_chip") == std::string("@x_chip_") + word);
    check_words(chip);
  }
  CHECK(text::word("x_chip_older", "en") == "STM32F107" && text::word("x_chip_tm4c123", "es") == "TM4C123BH6PZI7" && text::word("x_chip_newer", "es") == "N32G455VEL7 (serie E2/C3)");
  armor::json::Value odd;
  CHECK(armor::json::parse("{\"chip\":\"other\"}", odd));
  CHECK(value_of(facts::module_facts(odd), "x_chip") == "other");
  FINISH("test_device_facts");
}
