// ARMOR-NODE-SOLAR-HMI - what the screen reads of the solar equipment: the devices and the sums that ARMOR-SERVER answers with (the same names as GET /api/v1/solar).
// The screen reads no battery by wire. A value that is missing, of another type or out of the range of the contract is simply not there: it is never drawn as a zero.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "device_facts.hpp"
#include "json.hpp"

namespace armor::solarhmi {

using Reading = std::optional<double>;

// The limits of the contract (ARMOR-COMMON schemas solar_battery and solar_inverter).
constexpr std::size_t kMaxDevices = 32;
constexpr std::size_t kMaxModules = 16;
constexpr std::size_t kMaxCells = 32;
constexpr std::size_t kMaxWarnings = 32;
constexpr std::size_t kMaxStates = 48;
constexpr std::size_t kMaxLeftOut = 12;
constexpr std::size_t kMaxTemperatures = 8;
constexpr std::size_t kMaxCounters = 48;

// Who made it, as the node told the server; `deduced` when its protocol or model tells it and the equipment did not say it. Empty: not known, and never made up.
struct Maker {
  std::string name;
  bool deduced = false;
};

// A state of a module or of one of its cells that is not the normal one, with the battery's own word. `cell` counts from 0; -1: the module.
struct BatteryState {
  std::string column, word;
  int cell = -1;
};

// One temperature sensor of a module with what it measures: "bms", "cells" (label "1-5"), "mos", "ambient" or "probe"; state is the battery's own word when it says one.
struct TemperatureSensor {
  std::string kind, label, state;
  double c = 0;
};

// What the shared rules of ARMOR-COMMON tell of a module from its model and serial number (the contract's `hardware`). Empty fields: not known.
struct Hardware {
  bool known = false;
  int year = 0, cells_series = 0;
  std::string plant, revision, board, part, family;
};

struct Module {
  int n = 0;
  int console_port = 0;   // the console port of the node this module answers on (1..10); 0: not said
  std::string serial;     // only given to a screen whose account may order a battery, so that it is not typed
  bool present = false;
  Reading soc_percent, voltage_v, current_a, temperature_c;
  std::vector<double> cells_v;   // empty when the module does not say its cells, or says one that cannot be a cell voltage
  Maker maker;
  std::vector<BatteryState> states;
  std::vector<int> cells_unread;       // positions (from 0) of the cells the battery's electronics do not read
  std::vector<int> cells_balancing;    // positions (from 0) of the cells the BMS is balancing now; only meaningful when `balancing_known`
  bool balancing_known = false;        // the module said which cells (an empty list is "none"); false: it does not say
  std::vector<std::string> left_out;   // figures the node read as impossible and did not send
  // What the detail page of a battery tells besides its cells (the same facts Studio gives for a module; the serial number and the versions are not sent to a wall screen).
  std::string model, state;                                   // as the battery says it ("US5000", "Charge"); empty: not said
  Reading capacity_ah, full_capacity_ah, health_percent, cycles;
  std::vector<double> temperatures_c;                         // each sensor of the battery, when it says them one by one
  std::vector<std::pair<std::string, double>> counters;       // the counters of protections and errors, with the names the battery's console prints
  bool absent = false;                 // it stopped answering for longer than the node allows
  std::vector<int> soh_abnormal;       // positions (from 0) of the cells whose health the battery calls abnormal
  Facts facts;                         // the rest of what it says of itself, for its detail page (core/device_facts.hpp)
  std::vector<TemperatureSensor> sensors;   // every sensor with what it measures, when the node says it (else temperatures_c is a plain list)
  Reading temperature_low_c, temperature_high_c;   // the module's own lowest and highest cell temperature
  Hardware hardware;
  std::string firmware;   // its own version (soft_version, else main_soft_version), for its label; empty: not said
  std::string chip;       // the chip the server tells (older, newer, tm4c123 or a name), for its label; empty: not said
};

struct Battery {
  std::string node, device, model, state;
  bool stale = false, example = false, alarm = false, protecting = false;
  Reading soc_percent, voltage_v, current_a, power_w, capacity_ah, full_capacity_ah, energy_kwh;
  Reading balancing;   // how many cells the BMS is balancing now (a count: the contract does not say which)
  std::vector<Module> stack;
  Maker maker;
  Reading stack_health_percent;   // what the stack says of itself (pwrsys)
  Facts facts;                    // the rest of what the stack and the declared device say
  std::vector<std::string> mix_notes;   // what the shared rules say is wrong with the mix of modules (cells_mismatch, family_mismatch, master_older, voltage_mismatch)
};

struct Inverter {
  std::string node, device, mode;
  bool stale = false, example = false;
  Reading grid_v, out_w, load_percent, battery_v, battery_a, battery_percent, pv_w, heatsink_c;
  std::vector<std::string> warnings;
  Maker maker;
  Reading pv_today_wh, pv_total_wh, load_today_wh, load_total_wh;   // counted by the inverter itself
  Reading grid_hz, out_v, out_hz, out_va, pv_v, pv_a;
  Facts facts;                    // all it says, for its detail page
  Reading pv2_v, pv2_a, pv2_w;    // the second panel input: only an inverter with two says it (pv_v and pv_a are then the first, pv_w the sum)
  std::optional<bool> load_on;
  std::string output_priority, charger_priority;   // as configured at the unit (ratings): "utility_first", "solar_first", "sbu" ...; empty: not said
  Reading out_a;                  // the output current, only when the equipment says it
  std::string reported_mode;      // the unit's own finer word for `mode`: "bypass", "charging", "hybrid", "eco", "battery_test"; empty: it says no more than `mode`
  Reading grid_a, grid_w;         // what the unit measures of the grid, only when it says it: grid_w positive while taking from the grid
  std::string grid_direction;     // the way the node says the power goes at the grid: "import", "export" or "idle" (inside its threshold); empty: not said
  Reading battery_w;              // the battery power it reports (positive while charging)
  Reading pv3_v, pv3_a, pv3_w;    // a third panel input
  bool pv_a_calculated = false;   // the panel current is the power over the voltage: the protocol has none
  std::vector<std::string> not_reported;   // the required numbers this unit does not have: read as missing ("--"), never as 0
};

inline bool two_inputs(const Inverter& i) { return i.pv2_v.has_value(); }
inline Reading first_input_w(const Inverter& i) {
  if (!two_inputs(i) || !i.pv_w || !i.pv2_w) return two_inputs(i) ? Reading{} : i.pv_w;
  return *i.pv_w > *i.pv2_w ? *i.pv_w - *i.pv2_w : 0.0;
}

// The name of a temperature sensor, as the screen words it: its kind ("sensor_bms", "sensor_cells"...) and its label ("1-5").
inline std::string sensor_key(const TemperatureSensor& sensor) { return "sensor_" + sensor.kind; }

// The battery power of an inverter: its own figure, else voltage times current when both are there.
inline Reading inverter_battery_w(const Inverter& i) {
  if (i.battery_w) return i.battery_w;
  if (i.battery_v && i.battery_a) return *i.battery_v * *i.battery_a;
  return std::nullopt;
}

// No AC side (a charger, a monitor): its AC figures are unavailable, not zero.
inline bool no_ac_side(const Inverter& i) { return i.grid_v.value_or(0) == 0 && i.grid_hz.value_or(0) == 0 && i.out_v.value_or(0) == 0 && i.out_hz.value_or(0) == 0; }
inline Reading ac_figure(const Inverter& i, const Reading& figure) { return no_ac_side(i) ? Reading{} : figure; }

// The mode to show: what the inverter itself reports, as fine as it says it.
inline const std::string& shown_mode(const Inverter& i) { return i.reported_mode.empty() ? i.mode : i.reported_mode; }
// The inverter says it is in bypass: the house is wired straight to the grid. Never deduced from powers.
inline bool says_bypass(const Inverter& i) { return !i.stale && i.reported_mode == "bypass"; }

// The output current: the equipment's own figure, or else apparent power over output voltage, marked as computed. No figure when it cannot be told.
struct Current {
  Reading amps;
  bool computed = false;
};
inline Current output_current(const Inverter& i) {
  if (no_ac_side(i)) return {};
  if (i.out_a) return {i.out_a, false};
  if (!i.out_va || !i.out_v || *i.out_v < 50) return {};
  if (*i.out_va <= 0 && i.out_w.value_or(0) > 0) return {};   // watts with no apparent power: the unit does not give it
  return {*i.out_va / *i.out_v, true};
}

// Where the house is fed from, as ARMOR-COMMON docs/CONTRACTS.md ("Where the house is fed from") works it out. Shown only: the screen orders nothing of an inverter.
// "grid", "solar", "solar_battery", "battery", "off" or "unknown".
inline const char* supply_of(const Inverter& i) {
  if (i.stale || i.mode.empty() || i.mode == "unknown" || i.mode == "fault") return "unknown";
  if (i.mode == "standby" || i.mode == "power_on" || i.mode == "shutdown" || (i.load_on && !*i.load_on)) return "off";
  if (no_ac_side(i)) return "unknown";
  if (i.mode == "line") return "grid";
  if (i.mode != "battery" && i.mode != "power_saving") return "unknown";
  if (i.out_v && *i.out_v < 50) return "off";
  if (!(i.pv_w && *i.pv_w > 20)) return "battery";
  return i.battery_a && *i.battery_a < -1 ? "solar_battery" : "solar";
}

// The sums are the server's: the screen does not add up the equipment itself, so that it says what Studio and the phone say.
struct Totals {
  int inverters = 0, batteries = 0, stale = 0;
  Reading pv_w, load_w, battery_w, soc_percent, energy_kwh;
  Reading grid_w;   // what the inverters measure of the grid, summed by the server; missing when none measures it (never an estimate)
};

struct Snapshot {
  std::vector<Battery> batteries;
  std::vector<Inverter> inverters;
  Totals totals;
  bool orders_enabled = false;   // `battery_ops` of the list: the server has both of its switches on for a wall screen
  bool orders_may = false;       // and the account that asks may order
  bool orders_no_pin = false;    // what the server says is missing: the account of this wall panel has no PIN there yet
  std::size_t skipped = 0;   // entries that could not be read (or beyond the limit): the screen says that something is not shown
};

enum class ReadError { kNone, kTooBig, kNotJson, kShape };

namespace detail {

inline Reading number_in(const json::Value& object, std::string_view name, double lowest, double highest) {
  const json::Value* member = object.get(name);
  if (member == nullptr || !member->is_number() || member->number < lowest || member->number > highest) return std::nullopt;
  return member->number;
}

inline Maker maker_of(const json::Value& object) {
  Maker maker;
  maker.name = object.string_or("manufacturer", "");
  if (maker.name.size() > 32) maker.name.clear();
  maker.deduced = !maker.name.empty() && object.string_or("manufacturer_source", "") == "deduced";
  return maker;
}

inline Module module_of(const json::Value& value) {
  Module module;
  module.n = static_cast<int>(value.integer_or("n", 0, 0, static_cast<long long>(kMaxModules)));
  module.present = value.bool_or("present", false);
  module.console_port = static_cast<int>(value.integer_or("console_port", 0, 0, 10));
  if (const std::string serial = value.string_or("serial", ""); serial.size() <= 32) module.serial = serial;
  module.soc_percent = number_in(value, "soc_percent", 0, 100);
  module.voltage_v = number_in(value, "voltage_v", 0, 1000);
  module.current_a = number_in(value, "current_a", -1000, 1000);
  module.temperature_c = number_in(value, "temperature_c", -50, 200);
  const json::Value* cells = value.get("cells_v");
  if (cells != nullptr && cells->is_array() && cells->items.size() <= kMaxCells) {
    for (const json::Value& cell : cells->items) {
      // the position of a cell is its number: one bad value drops the whole list instead of shifting the others
      if (!cell.is_number() || cell.number < 0 || cell.number > 10) { module.cells_v.clear(); break; }
      module.cells_v.push_back(cell.number);
    }
  }
  module.maker = maker_of(value);
  const json::Value* flags = value.get("flags");
  if (flags != nullptr && flags->is_array()) {
    for (const json::Value& flag : flags->items) {
      if (module.states.size() == kMaxStates) break;
      if (!flag.is_object()) continue;
      BatteryState state{flag.string_or("column", ""), flag.string_or("word", ""), static_cast<int>(flag.integer_or("cell", -1, -1, static_cast<long long>(kMaxCells) - 1))};
      if (!state.column.empty() && !state.word.empty() && state.column.size() <= 24 && state.word.size() <= 16) module.states.push_back(std::move(state));
    }
  }
  const json::Value* unread = value.get("cells_unread");
  if (unread != nullptr && unread->is_array()) {
    for (const json::Value& entry : unread->items) {
      if (module.cells_unread.size() == kMaxCells) break;
      if (entry.is_number() && entry.number >= 0 && entry.number < static_cast<double>(kMaxCells)) module.cells_unread.push_back(static_cast<int>(entry.number));
    }
  }
  const json::Value* balancing = value.get("cells_balancing");
  if (balancing != nullptr && balancing->is_array()) {
    module.balancing_known = true;
    for (const json::Value& entry : balancing->items) {
      if (module.cells_balancing.size() == kMaxCells) break;
      if (entry.is_number() && entry.number >= 0 && entry.number < static_cast<double>(kMaxCells)) module.cells_balancing.push_back(static_cast<int>(entry.number));
    }
  }
  const json::Value* left_out = value.get("left_out");
  if (left_out != nullptr && left_out->is_array()) {
    for (const json::Value& entry : left_out->items) {
      if (module.left_out.size() == kMaxLeftOut) break;
      if (entry.is_string() && entry.text.size() <= 16) module.left_out.push_back(entry.text);
    }
  }
  module.model = value.string_or("model", "");
  if (module.model.size() > 32) module.model.clear();
  module.state = value.string_or("state", "");
  if (module.state.size() > 24) module.state.clear();
  module.capacity_ah = number_in(value, "capacity_ah", 0, 100000);
  module.full_capacity_ah = number_in(value, "full_capacity_ah", 0, 100000);
  module.health_percent = number_in(value, "health_percent", 0, 100);
  module.cycles = number_in(value, "cycles", 0, 1000000);
  const json::Value* temperatures = value.get("temperatures_c");
  if (temperatures != nullptr && temperatures->is_array() && temperatures->items.size() <= kMaxTemperatures) {
    for (const json::Value& entry : temperatures->items) {
      if (!entry.is_number() || entry.number < -50 || entry.number > 200) { module.temperatures_c.clear(); break; }   // the position is the sensor: one bad value drops the list
      module.temperatures_c.push_back(entry.number);
    }
  }
  const json::Value* counters = value.get("counters");
  if (counters != nullptr && counters->is_object()) {
    for (std::size_t i = 0; i < counters->items.size() && module.counters.size() < kMaxCounters; ++i) {
      const json::Value& count = counters->items[i];
      const std::string& name = counters->names[i];
      if (count.is_number() && count.number >= 0 && count.number <= 9999999999.0 && !name.empty() && name.size() <= 32) module.counters.emplace_back(name, count.number);
    }
  }
  module.absent = value.bool_or("absent", false);
  const json::Value* abnormal = value.get("soh_abnormal");
  if (abnormal != nullptr && abnormal->is_array()) {
    for (const json::Value& entry : abnormal->items) {
      if (module.soh_abnormal.size() == kMaxCells) break;
      if (entry.is_number() && entry.number >= 0 && entry.number < static_cast<double>(kMaxCells)) module.soh_abnormal.push_back(static_cast<int>(entry.number));
    }
  }
  module.facts = facts::module_facts(value);
  module.firmware = value.string_or("soft_version", "");
  if (module.firmware.empty()) module.firmware = value.string_or("main_soft_version", "");
  if (module.firmware.size() > 24) module.firmware.clear();
  module.chip = value.string_or("chip", "");
  if (module.chip.size() > 24) module.chip.clear();
  module.temperature_low_c = number_in(value, "temperature_low_c", -50, 200);
  module.temperature_high_c = number_in(value, "temperature_high_c", -50, 200);
  const json::Value* sensors = value.get("temperature_sensors");
  if (sensors != nullptr && sensors->is_array() && sensors->items.size() <= kMaxTemperatures) {
    for (const json::Value& entry : sensors->items) {
      if (!entry.is_object()) continue;
      TemperatureSensor sensor;
      sensor.kind = entry.string_or("kind", "");
      bool known = false;
      for (const char* one : {"bms", "cells", "mos", "ambient", "probe"}) known = known || sensor.kind == one;
      const Reading c = number_in(entry, "c", -50, 200);
      if (!known || !c) continue;
      sensor.c = *c;
      sensor.label = entry.string_or("label", "");
      if (sensor.label.size() > 12) sensor.label.clear();
      sensor.state = entry.string_or("state", "");
      if (sensor.state.size() > 16) sensor.state.clear();
      module.sensors.push_back(std::move(sensor));
    }
  }
  const json::Value* hardware = value.get("hardware");
  if (hardware != nullptr && hardware->is_object()) {
    Hardware& h = module.hardware;
    h.known = true;
    h.year = static_cast<int>(hardware->integer_or("year", 0, 2010, 2099));
    h.cells_series = static_cast<int>(hardware->integer_or("cells_series", 0, 1, 32));
    const auto text = [hardware](const char* name, std::size_t most) { std::string said = hardware->string_or(name, ""); if (said.size() > most) said.clear(); return said; };
    h.plant = text("plant", 1); h.revision = text("revision", 2); h.board = text("board", 32); h.part = text("part", 20); h.family = text("family", 24);
  }
  return module;
}

inline Battery battery_of(const json::Value& reading) {
  Battery battery;
  battery.model = reading.string_or("model", "");
  battery.maker = maker_of(reading);
  battery.state = reading.string_or("state", "");
  battery.alarm = reading.bool_or("alarm", false);
  battery.protecting = reading.bool_or("protecting", false);
  battery.soc_percent = number_in(reading, "soc_percent", 0, 100);
  battery.voltage_v = number_in(reading, "voltage_v", 0, 1000);
  battery.current_a = number_in(reading, "current_a", -1000, 1000);
  battery.power_w = number_in(reading, "power_w", -1000000, 1000000);
  battery.capacity_ah = number_in(reading, "capacity_ah", 0, 100000);
  battery.full_capacity_ah = number_in(reading, "full_capacity_ah", 0, 100000);
  battery.energy_kwh = number_in(reading, "energy_kwh", 0, 10000);
  battery.balancing = number_in(reading, "balancing", 0, 512);
  const json::Value* system = reading.get("bms_system");
  if (system != nullptr && system->is_object()) battery.stack_health_percent = number_in(*system, "health_percent", 0, 100);
  const json::Value* stack = reading.get("stack");
  if (stack != nullptr && stack->is_array()) {
    for (const json::Value& entry : stack->items) {
      if (battery.stack.size() == kMaxModules) break;
      if (entry.is_object()) battery.stack.push_back(module_of(entry));
    }
  }
  const json::Value* mix = reading.get("mix_notes");
  if (mix != nullptr && mix->is_array()) {
    for (const json::Value& note : mix->items) {
      if (!note.is_string() || battery.mix_notes.size() == 8) continue;
      for (const char* one : {"cells_mismatch", "family_mismatch", "master_older", "voltage_mismatch"}) if (note.text == one) battery.mix_notes.push_back(note.text);
    }
  }
  return battery;
}

inline Inverter inverter_of(const json::Value& reading) {
  Inverter inverter;
  inverter.mode = reading.string_or("mode", "unknown");
  const std::string finer = reading.string_or("reported_mode", "");
  for (const char* known : {"bypass", "charging", "hybrid", "eco", "battery_test"})
    if (finer == known) inverter.reported_mode = finer;
  inverter.maker = maker_of(reading);
  inverter.grid_v = number_in(reading, "grid_v", 0, 600);
  inverter.out_w = number_in(reading, "out_w", 0, 100000);
  inverter.load_percent = number_in(reading, "load_percent", 0, 200);
  inverter.battery_v = number_in(reading, "battery_v", 0, 1000);
  inverter.battery_a = number_in(reading, "battery_a", -1000, 1000);
  inverter.battery_percent = number_in(reading, "battery_percent", 0, 100);
  inverter.pv_w = number_in(reading, "pv_w", 0, 100000);
  inverter.heatsink_c = number_in(reading, "heatsink_c", -50, 200);
  inverter.pv_total_wh = number_in(reading, "pv_energy_total_wh", 0, 1e12);
  inverter.grid_hz = number_in(reading, "grid_hz", 0, 100);
  inverter.out_v = number_in(reading, "out_v", 0, 600);
  inverter.out_hz = number_in(reading, "out_hz", 0, 100);
  inverter.out_va = number_in(reading, "out_va", 0, 1000000);
  inverter.out_a = number_in(reading, "out_a", 0, 2000);   // the limit of the contract
  inverter.pv_v = number_in(reading, "pv_v", 0, 1500);
  inverter.pv_a = number_in(reading, "pv_a", 0, 500);
  inverter.pv2_v = number_in(reading, "pv2_v", 0, 1500);
  inverter.pv2_a = number_in(reading, "pv2_a", 0, 500);
  inverter.pv2_w = number_in(reading, "pv2_w", 0, 100000);
  inverter.grid_a = number_in(reading, "grid_a", 0, 2000);
  inverter.grid_w = number_in(reading, "grid_w", -1000000, 1000000);
  {
    const std::string direction = reading.string_or("grid_direction", "");
    if (inverter.grid_w && (direction == "import" || direction == "export" || direction == "idle")) inverter.grid_direction = direction;   // only with its figure
  }
  inverter.battery_w = number_in(reading, "battery_w", -1000000, 1000000);
  inverter.pv3_v = number_in(reading, "pv3_v", 0, 1500);
  inverter.pv3_a = number_in(reading, "pv3_a", 0, 500);
  inverter.pv3_w = number_in(reading, "pv3_w", 0, 100000);
  inverter.pv_a_calculated = reading.string_or("pv_a_source", "") == "calculated";
  // what the unit does not have is missing, never a 0: the screen then shows "--" wherever it would show the figure
  if (const json::Value* missing = reading.get("not_reported"); missing != nullptr && missing->is_array()) {
    for (const json::Value& name : missing->items) {
      if (!name.is_string() || inverter.not_reported.size() == 16) continue;
      struct Field { const char* name; Reading* into; };
      const Field fields[] = {{"grid_v", &inverter.grid_v}, {"grid_hz", &inverter.grid_hz}, {"out_v", &inverter.out_v}, {"out_hz", &inverter.out_hz}, {"out_va", &inverter.out_va},
                              {"out_w", &inverter.out_w}, {"load_percent", &inverter.load_percent}, {"battery_v", &inverter.battery_v}, {"battery_a", &inverter.battery_a},
                              {"battery_percent", &inverter.battery_percent}, {"pv_v", &inverter.pv_v}, {"pv_a", &inverter.pv_a}, {"pv_w", &inverter.pv_w}, {"heatsink_c", &inverter.heatsink_c}};
      for (const Field& f : fields) if (name.text == f.name) { f.into->reset(); inverter.not_reported.push_back(name.text); }
    }
  }
  if (const json::Value* on = reading.get("load_on"); on != nullptr) inverter.load_on = reading.bool_or("load_on", true);
  if (const json::Value* ratings = reading.get("ratings"); ratings != nullptr && ratings->is_object()) {
    const auto word = [ratings](const char* name, std::initializer_list<const char*> known) {
      const std::string said = ratings->string_or(name, "");
      for (const char* one : known)
        if (said == one) return said;
      return std::string();
    };
    inverter.output_priority = word("output_priority", {"utility_first", "solar_first", "sbu"});
    inverter.charger_priority = word("charger_priority", {"utility_first", "solar_first", "solar_and_utility", "solar_only"});
  }
  const json::Value* energy = reading.get("energy");
  if (energy != nullptr && energy->is_object()) {
    inverter.pv_today_wh = number_in(*energy, "pv_today_wh", 0, 1e12);
    inverter.load_today_wh = number_in(*energy, "load_today_wh", 0, 1e12);
    inverter.load_total_wh = number_in(*energy, "load_total_wh", 0, 1e12);
  }
  const json::Value* warnings = reading.get("warnings");
  if (warnings != nullptr && warnings->is_array()) {
    for (const json::Value& warning : warnings->items) {
      if (inverter.warnings.size() == kMaxWarnings) break;
      if (warning.is_string()) inverter.warnings.push_back(warning.text);
    }
  }
  return inverter;
}

}  // namespace detail

// Reads one answer. On any error `out` is left empty: half an answer is never shown.
// The shared JSON reader takes at most 64 KB and 4096 values, so the answer has to be the compact one meant for a small screen.
inline ReadError read_snapshot(std::string_view text, Snapshot& out) {
  out = Snapshot{};
  if (text.size() > json::kMaxText) return ReadError::kTooBig;
  json::Value document;
  if (!json::parse(text, document)) return ReadError::kNotJson;
  const json::Value* devices = document.get("devices");
  const json::Value* totals = document.get("totals");
  if (devices == nullptr || !devices->is_array() || totals == nullptr || !totals->is_object()) return ReadError::kShape;

  for (const json::Value& entry : devices->items) {
    const json::Value* reading = entry.get("reading");
    const std::string node = entry.string_or("node_id", ""), device = entry.string_or("device", ""), kind = entry.string_or("kind", "");
    const bool known = kind == "battery" || kind == "inverter";
    if (node.empty() || device.empty() || !known || reading == nullptr || !reading->is_object() || out.batteries.size() + out.inverters.size() == kMaxDevices) {
      ++out.skipped;
      continue;
    }
    if (kind == "battery") {
      Battery battery = detail::battery_of(*reading);
      battery.node = node;
      battery.device = device;
      battery.stale = entry.bool_or("stale", true);   // what does not say it is fresh is not taken as fresh
      if (!battery.stack.empty()) {   // the answer of one device: its facts (the list has no modules and needs none)
        battery.facts = facts::stack_facts(entry, *reading);
        for (Module& module : battery.stack) facts::add_module_day(module.facts, entry, module.n);
      }
      battery.example = entry.bool_or("example", false);
      out.batteries.push_back(std::move(battery));
    } else {
      Inverter inverter = detail::inverter_of(*reading);
      inverter.node = node;
      inverter.device = device;
      inverter.stale = entry.bool_or("stale", true);
      inverter.facts = facts::inverter_facts(entry, *reading);
      inverter.example = entry.bool_or("example", false);
      out.inverters.push_back(std::move(inverter));
    }
  }

  if (const json::Value* orders = document.get("battery_ops"); orders != nullptr && orders->is_object()) {
    out.orders_enabled = orders->bool_or("enabled", false);
    out.orders_may = orders->bool_or("may", false);
    if (const json::Value* missing = orders->get("missing"); missing != nullptr && missing->is_array())
      for (const json::Value& item : missing->items) out.orders_no_pin = out.orders_no_pin || item.text == "pin_not_set";
  }

  out.totals.inverters = static_cast<int>(totals->integer_or("inverters", 0, 0, 1000));
  out.totals.batteries = static_cast<int>(totals->integer_or("batteries", 0, 0, 1000));
  out.totals.stale = static_cast<int>(totals->integer_or("stale", 0, 0, 1000));
  out.totals.pv_w = detail::number_in(*totals, "pv_w", 0, 100000000);
  out.totals.load_w = detail::number_in(*totals, "load_w", 0, 100000000);
  out.totals.battery_w = detail::number_in(*totals, "battery_w", -100000000, 100000000);
  out.totals.soc_percent = detail::number_in(*totals, "soc_percent", 0, 100);
  out.totals.energy_kwh = detail::number_in(*totals, "energy_kwh", 0, 1000000);
  out.totals.grid_w = detail::number_in(*totals, "grid_w", -100000000, 100000000);
  return ReadError::kNone;
}

}  // namespace armor::solarhmi
