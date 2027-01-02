// ARMOR-NODE-SOLAR-HMI - everything the server tells of one piece of equipment besides the figures the pages draw, as rows "name: value" in the order a detail page shows them: who made
// it, its versions and limits, what the stack says of itself, an inverter with its ratings and parallel units. A field that is not there, or is not of its type, has no row. A serial number
// has a row whenever the server sends it. Pure: tested on a computer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <initializer_list>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "json.hpp"

namespace armor::solarhmi {

// One row. `word` is a key of core/screen_text.hpp. A value that starts with '@' is a word key too (on, off). With an empty value the row is the title of a section.
struct Fact {
  std::string_view word;
  std::string value;
  std::string suffix;   // after the name of the row: "2", "(L1)"; may be empty
};
using Facts = std::vector<Fact>;

constexpr std::size_t kMaxFacts = 160;

namespace facts {

inline std::string number_text(double value) {
  char out[32];
  if (std::fabs(value - std::round(value)) < 0.0005) std::snprintf(out, sizeof out, "%.0f", value);
  else if (std::fabs(value * 10 - std::round(value * 10)) < 0.005) std::snprintf(out, sizeof out, "%.1f", value);
  else std::snprintf(out, sizeof out, "%.2f", value);
  return out;
}

inline const json::Value* member(const json::Value& object, std::string_view name) { return object.is_object() ? object.get(name) : nullptr; }

// The value of a member as a person reads it, "" when it is not there or is not a figure, a short text or a yes/no.
inline std::string text_of(const json::Value& object, std::string_view name, const char* unit = "") {
  const json::Value* found = member(object, name);
  if (found == nullptr) return "";
  std::string out;
  if (found->is_number()) {
    if (!std::isfinite(found->number) || std::fabs(found->number) > 1e12) return "";
    out = number_text(found->number);
  } else if (found->is_string()) {
    if (found->text.size() > 64) return "";
    out = found->text;
  } else if (found->type == json::Type::kBool) {
    return found->boolean ? "@value_on" : "@value_off";
  } else {
    return "";
  }
  if (!out.empty() && unit[0] != '\0') out += std::string(" ") + unit;
  return out;
}

inline void add(Facts& list, std::string_view word, std::string value, std::string suffix = {}) {
  if (!value.empty() && list.size() < kMaxFacts) list.push_back({word, std::move(value), std::move(suffix)});
}

inline void take(Facts& list, std::string_view word, const json::Value& object, std::string_view name, const char* unit = "") { add(list, word, text_of(object, name, unit)); }

// A title, taken back by `close_section` when nothing came after it.
inline std::size_t section(Facts& list, std::string_view word) {
  list.push_back({word, std::string(), std::string()});
  return list.size();
}
inline void close_section(Facts& list, std::size_t at) {
  if (list.size() == at) list.pop_back();
}

// Several figures on one row, "a   b"; empty ones are left out.
inline std::string joined(std::initializer_list<std::string> parts) {
  std::string out;
  for (const std::string& part : parts) {
    if (part.empty() || part.front() == '@') continue;
    out += (out.empty() ? "" : "   ") + part;
  }
  return out;
}

inline std::string list_of(const json::Value& object, std::string_view name);

// A value the server says in English: the word of the screen when it is one of the known ones, else as it came.
inline std::string known_value(const std::string& said, std::initializer_list<std::string_view> known, std::string_view prefix) {
  for (const std::string_view one : known)
    if (said == one) return std::string(prefix) + said;
  return said;
}

// The row of the screen a figure of the message belongs to ("out_va": the output), for the list of figures held at a limit; a name that is not known stays as it came.
inline std::string figure_word(const std::string& name) {
  const auto starts = [&name](std::string_view head) { return name.compare(0, head.size(), head) == 0; };
  if (starts("grid_")) return "@grid";
  if (starts("out_")) return "@output";
  if (name == "load_percent") return "@load_percent";
  if (starts("battery_")) return "@battery_power";
  if (starts("pv")) return "@pv";
  if (starts("heatsink")) return "@heatsink";
  if (starts("bus_")) return "@x_bus";
  return name;
}

inline std::string list_of(const json::Value& object, std::string_view name) {
  const json::Value* found = member(object, name);
  if (found == nullptr || !found->is_array()) return "";
  std::string out;
  for (const json::Value& item : found->items) {
    if (out.size() > 200) break;
    const std::string one = item.is_string() ? item.text : item.is_number() ? number_text(item.number) : std::string();
    if (!one.empty()) out += (out.empty() ? "" : ", ") + one;
  }
  return out;
}

// What one module of a battery says of itself besides its figures and cells.
inline Facts module_facts(const json::Value& module) {
  Facts list;
  std::size_t at = section(list, "x_identity");
  take(list, "x_serial", module, "serial");
  take(list, "x_board", module, "board");
  take(list, "x_board_version", module, "board_version");
  take(list, "x_firmware", module, "soft_version");
  take(list, "x_main_firmware", module, "main_soft_version");
  take(list, "x_boot", module, "boot_version");
  take(list, "x_comm", module, "comm_version");
  take(list, "x_released", module, "release_date");
  // the chip by its name (STM32F107, N32G455VEL7, TM4C123BH6PZI7), not the word of the message; a word the screen does not know is shown as it came
  if (const std::string chip = text_of(module, "chip"); chip == "older" || chip == "newer" || chip == "tm4c123" || chip == "unknown") add(list, "x_chip", "@x_chip_" + chip);
  else add(list, "x_chip", chip);
  take(list, "x_spec", module, "specification");
  take(list, "x_cell_count", module, "cell_count");
  take(list, "x_max_charge", module, "max_charge_a", "A");
  take(list, "x_max_discharge", module, "max_discharge_a", "A");
  take(list, "x_baud", module, "console_baud");
  add(list, "x_soh_counts", list_of(module, "soh_counts"));
  close_section(list, at);
  // what the shared rules tell from the model and the serial number: shown as deduced, never as what the battery said
  if (const json::Value* hw = member(module, "hardware"); hw != nullptr && hw->is_object()) {
    at = section(list, "x_hw");
    take(list, "x_hw_year", *hw, "year");
    take(list, "x_hw_plant", *hw, "plant");
    take(list, "x_hw_revision", *hw, "revision");
    take(list, "x_hw_board", *hw, "board");
    take(list, "x_hw_part", *hw, "part");
    take(list, "x_hw_cells", *hw, "cells_series");
    close_section(list, at);
  }
  if (const json::Value* event = member(module, "last_event"); event != nullptr && event->is_object()) {
    at = section(list, "x_last_event");
    take(list, "x_time", *event, "time");
    add(list, "x_reading", joined({text_of(*event, "voltage_v", "V"), text_of(*event, "current_a", "A"), text_of(*event, "temperature_c", "C"), text_of(*event, "percent", "%")}));
    add(list, "x_state", joined({text_of(*event, "base_state"), text_of(*event, "voltage_state"), text_of(*event, "current_state"), text_of(*event, "temperature_state"),
                                 text_of(*event, "coulomb_state"), text_of(*event, "power_events"), text_of(*event, "battery_events"), text_of(*event, "system_fault")}));
    close_section(list, at);
  }
  return list;
}

// What the server saw of one module today (`day_cells` of the device) and the newest entries of its event log (`events`), added after its own facts.
inline void add_module_day(Facts& list, const json::Value& device, int module) {
  if (const json::Value* day = member(device, "day_cells"); day != nullptr) {
    if (const json::Value* modules = member(*day, "modules"); modules != nullptr && modules->is_array()) {
      for (const json::Value& one : modules->items) {
        if (one.integer_or("n", 0, 0, 64) != module) continue;
        const std::size_t at = section(list, "x_today");
        for (const char* end : {"min", "max"}) {
          if (const json::Value* reach = member(one, end); reach != nullptr && reach->is_object())
            add(list, end, joined({text_of(*reach, "v", "V"), reach->get("cell") != nullptr ? "(" + number_text(static_cast<double>(reach->integer_or("cell", 0, 0, 64) + 1)) + ")" : std::string()}));
        }
        take(list, "spread", one, "delta_v", "V");
        close_section(list, at);
      }
    }
  }
  if (const json::Value* events = member(device, "events"); events != nullptr && events->is_array()) {
    const std::size_t at = section(list, "x_events");
    for (const json::Value& logged : events->items) {
      if (logged.integer_or("n", 0, 0, 64) != module) continue;
      if (const json::Value* event = member(logged, "event"); event != nullptr)
        add(list, "x_time", joined({text_of(*event, "time"), text_of(*event, "base_state"), text_of(*event, "voltage_state"), text_of(*event, "current_state"), text_of(*event, "temperature_state"),
                                    text_of(*event, "power_events"), text_of(*event, "battery_events"), text_of(*event, "system_fault")}));
    }
    close_section(list, at);
  }
}

inline void declared_facts(Facts& list, const json::Value& device) {
  if (const json::Value* declared = member(device, "registration"); declared != nullptr) {
    take(list, "x_declared_model", *declared, "model");
    take(list, "x_protocol", *declared, "protocol");
    take(list, "x_connection", *declared, "connection");
  }
}

// What a stack says of itself as a whole.
inline Facts stack_facts(const json::Value& device, const json::Value& reading) {
  Facts list;
  std::size_t at = section(list, "x_stack");
  declared_facts(list, device);
  take(list, "modules", reading, "modules");
  take(list, "x_absent", reading, "modules_absent");
  take(list, "cycles", reading, "cycles");
  take(list, "health", reading, "health_percent", "%");
  take(list, "x_power", reading, "power_w", "W");
  take(list, "stored_energy", reading, "energy_kwh", "kWh");
  take(list, "x_charge_mos", reading, "charge_mos");
  take(list, "x_discharge_mos", reading, "discharge_mos");
  close_section(list, at);
  if (const json::Value* system = member(reading, "bms_system"); system != nullptr && system->is_object()) {
    at = section(list, "x_bms_system");
    add(list, "modules", joined({text_of(*system, "modules_present"), text_of(*system, "modules_total")}));
    take(list, "x_asleep", *system, "modules_sleep");
    take(list, "soc", *system, "soc_percent", "%");
    take(list, "health", *system, "health_percent", "%");
    add(list, "capacity", joined({text_of(*system, "remaining_ah", "Ah"), text_of(*system, "full_capacity_ah", "Ah")}));
    add(list, "x_charge_limit", joined({text_of(*system, "charge_voltage_v", "V"), text_of(*system, "charge_current_a", "A")}));
    add(list, "x_discharge_limit", joined({text_of(*system, "discharge_voltage_v", "V"), text_of(*system, "discharge_current_a", "A")}));
    close_section(list, at);
  }
  return list;
}

inline void rating_facts(Facts& list, std::string_view title, const json::Value& reading, std::string_view name) {
  const json::Value* ratings = member(reading, name);
  if (ratings == nullptr || !ratings->is_object()) return;
  const std::size_t at = section(list, title);
  add(list, "grid", text_of(*ratings, "grid_rating_v", "V"));
  add(list, "output", joined({text_of(*ratings, "out_rating_v", "V"), text_of(*ratings, "out_rating_hz", "Hz"), text_of(*ratings, "out_rating_va", "VA"), text_of(*ratings, "out_rating_w", "W")}));
  take(list, "battery_power", *ratings, "battery_rating_v", "V");
  take(list, "x_recharge_v", *ratings, "battery_recharge_v", "V");
  take(list, "x_under_v", *ratings, "battery_under_v", "V");
  take(list, "x_bulk_v", *ratings, "battery_bulk_v", "V");
  take(list, "x_float_v", *ratings, "battery_float_v", "V");
  take(list, "x_max_charge", *ratings, "max_charge_a", "A");
  take(list, "x_max_ac_charge", *ratings, "max_ac_charge_a", "A");
  add(list, "x_battery_type", known_value(text_of(*ratings, "battery_type"), {"flooded", "user"}, "@bt_"));
  add(list, "x_input_range", known_value(text_of(*ratings, "input_range"), {"appliance"}, "@ir_"));
  for (const auto& [row, member_name, prefix] : {std::tuple{"x_output_priority", "output_priority", "@opri_"}, std::tuple{"x_charger_priority", "charger_priority", "@cpri_"}}) {
    const std::string said = text_of(*ratings, member_name);
    const bool known = said == "utility_first" || said == "solar_first" || said == "sbu" || said == "solar_and_utility" || said == "solar_only";
    add(list, row, known ? prefix + said : said);
  }
  close_section(list, at);
}

// All of an inverter.
inline Facts inverter_facts(const json::Value& device, const json::Value& reading) {
  Facts list;
  std::size_t at = section(list, "x_identity");
  declared_facts(list, device);
  take(list, "x_firmware", reading, "firmware");
  take(list, "x_serial", reading, "serial");
  close_section(list, at);

  at = section(list, "x_now");
  add(list, "grid", joined({text_of(reading, "grid_v", "V"), text_of(reading, "grid_hz", "Hz")}));
  add(list, "output", joined({text_of(reading, "out_v", "V"), text_of(reading, "out_hz", "Hz"), text_of(reading, "out_va", "VA"), text_of(reading, "out_w", "W")}));
  take(list, "load_percent", reading, "load_percent", "%");
  const bool two = member(reading, "pv2_v") != nullptr;   // pv_w is then the sum, said apart from the first input's volts and amps
  add(list, "pv", joined({text_of(reading, "pv_v", "V"), text_of(reading, "pv_a", "A"), two ? std::string() : text_of(reading, "pv_w", "W")}));
  if (two) add(list, "pv_total", text_of(reading, "pv_w", "W"));
  add(list, "x_pv2", joined({text_of(reading, "pv2_v", "V"), text_of(reading, "pv2_a", "A"), text_of(reading, "pv2_w", "W")}));
  add(list, "battery_power", joined({text_of(reading, "battery_v", "V"), text_of(reading, "battery_a", "A"), text_of(reading, "battery_percent", "%")}));
  take(list, "x_bus", reading, "bus_v", "V");
  take(list, "heatsink", reading, "heatsink_c", "C");
  take(list, "x_ac_charging", reading, "ac_charging");
  take(list, "x_pv_charging", reading, "pv_charging");
  take(list, "x_load_on", reading, "load_on");
  add(list, "x_parallel_total", joined({text_of(reading, "total_out_w", "W"), text_of(reading, "total_out_va", "VA"), text_of(reading, "total_load_percent", "%"), text_of(reading, "total_charging_a", "A")}));
  if (const json::Value* clamped = member(reading, "clamped"); clamped != nullptr && clamped->is_array()) {   // one row for each figure held at a limit
    std::vector<std::string> said;
    for (const json::Value& item : clamped->items) {
      if (!item.is_string()) continue;
      const std::string what = figure_word(item.text);
      if (std::find(said.begin(), said.end(), what) != said.end()) continue;
      said.push_back(what);
      add(list, "x_clamped", what);
    }
  }
  close_section(list, at);

  if (const json::Value* energy = member(reading, "energy"); energy != nullptr && energy->is_object()) {
    at = section(list, "x_energy");
    for (const char* side : {"pv", "load"}) {
      const std::string base = side;
      const auto kwh = [&](const char* span) {
        const json::Value* found = energy->get(base + "_" + span + "_wh");
        return found != nullptr && found->is_number() && found->number >= 0 && found->number <= 1e12 ? number_text(std::round(found->number / 100.0) / 10.0) + " kWh" : std::string();
      };
      const std::string_view what = base == "pv" ? "solar_power" : "load_power";
      add(list, what, kwh("today"), "@energy_today");
      add(list, what, kwh("month"), "@x_month");
      add(list, what, kwh("year"), "@x_year");
      add(list, what, kwh("total"), "@energy_total");
    }
    take(list, "x_day", *energy, "day");
    close_section(list, at);
  }

  rating_facts(list, "x_ratings", reading, "ratings");
  rating_facts(list, "x_defaults", reading, "defaults");

  at = section(list, "x_options");
  add(list, "value_on", list_of(reading, "options_on"));
  add(list, "value_off", list_of(reading, "options_off"));
  add(list, "x_charge_choices", list_of(reading, "charge_current_options_a"));
  add(list, "x_ac_charge_choices", list_of(reading, "ac_charge_current_options_a"));
  close_section(list, at);

  if (const json::Value* bms = member(reading, "bms"); bms != nullptr && bms->is_object()) {
    at = section(list, "x_inverter_bms");
    take(list, "x_connected", *bms, "connected");
    take(list, "soc", *bms, "soc_percent", "%");
    take(list, "x_force_charge", *bms, "force_charge");
    take(list, "x_stop_discharge", *bms, "stop_discharge");
    take(list, "x_stop_charge", *bms, "stop_charge");
    take(list, "x_bulk_v", *bms, "bulk_v", "V");
    take(list, "x_float_v", *bms, "float_v", "V");
    take(list, "x_under_v", *bms, "cutoff_v", "V");
    take(list, "x_max_charge", *bms, "max_charge_a", "A");
    take(list, "x_max_discharge", *bms, "max_discharge_a", "A");
    close_section(list, at);
  }

  if (const json::Value* units = member(reading, "units"); units != nullptr && units->is_array()) {
    for (const json::Value& unit : units->items) {
      at = list.size() < kMaxFacts ? section(list, "x_unit") : list.size();
      if (at == 0 || list.empty() || list.back().word != "x_unit") break;
      list.back().suffix = text_of(unit, "unit");
      take(list, "x_serial", unit, "serial");
      add(list, "x_mode", known_value(text_of(unit, "mode"), {"power_on", "standby", "line", "battery", "fault", "power_saving", "shutdown", "unknown"}, "@mode_"));
      take(list, "x_fault_code", unit, "fault_code");
      add(list, "grid", text_of(unit, "grid_v", "V"));
      add(list, "output", joined({text_of(unit, "out_v", "V"), text_of(unit, "out_va", "VA"), text_of(unit, "out_w", "W"), text_of(unit, "load_percent", "%")}));
      add(list, "battery_power", joined({text_of(unit, "battery_v", "V"), text_of(unit, "battery_percent", "%"), text_of(unit, "charging_a", "A")}));
      add(list, "pv", text_of(unit, "pv_v", "V"));
      close_section(list, at);
    }
  }
  return list;
}

}  // namespace facts
}  // namespace armor::solarhmi
