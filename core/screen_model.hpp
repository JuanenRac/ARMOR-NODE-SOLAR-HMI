// ARMOR-NODE-SOLAR-HMI - what the pages of the screen list, worked out from one answer of the server: the alarms to show and how numbers are written. Nothing here draws.
// A value that is missing is written "--", never as a zero.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

#include "solar_data.hpp"
#include "solar_view.hpp"
#include "write_gate.hpp"

namespace armor::solarhmi {

struct AlarmItem {
  Level level = Level::kWarn;
  const char* key = "";     // a word of the table of the screen
  std::string device;       // "node/device"
  int module = 0;           // 0: the whole device
  int cell = 0;             // 0: not a cell
  std::string detail;       // a number or the text the equipment sent
  std::string limit{};      // the limit the number passed, "" when there is none
};

inline std::string format_number(double value, int places) {
  char text[32];
  std::snprintf(text, sizeof text, "%.*f", places, value);
  // a value that rounds to zero has no sign: "-0 W" says nothing
  if (text[0] == '-' && std::string_view(text + 1).find_first_not_of("0.") == std::string_view::npos) return text + 1;
  return text;
}

// "--" for a missing value; watts above a thousand are written in kilowatts.
inline std::string format_power(const Reading& watts) {
  if (!watts) return "--";
  if (std::fabs(*watts) >= 1000.0) return format_number(*watts / 1000.0, 2) + " kW";
  return format_number(*watts, 0) + " W";
}

inline std::string format_value(const Reading& value, int places, const char* unit) {
  if (!value) return "--";
  return format_number(*value, places) + " " + unit;
}

// Watt-hours as the inverter counts them, written in kilowatt-hours.
inline std::string format_energy(const Reading& watt_hours) {
  if (!watt_hours) return "--";
  return format_number(*watt_hours / 1000.0, 1) + " kWh";
}

inline std::string format_percent(const Reading& value) { return value ? format_number(*value, 0) + " %" : std::string("--"); }

// "Pylon", or "Daly (deduced)" with the word given; empty when the maker is not known.
inline std::string maker_text(const Maker& maker, const std::string& deduced_word) {
  if (maker.name.empty()) return "";
  return maker.deduced ? maker.name + " (" + deduced_word + ")" : maker.name;
}

// The maker of a stack: its own, or that of its first module that says one.
inline Maker stack_maker(const Battery& battery) {
  if (!battery.maker.name.empty()) return battery.maker;
  for (const Module& module : battery.stack)
    if (!module.maker.name.empty()) return module.maker;
  return Maker{};
}

// The key of the word for the mode of an inverter; a mode the screen does not know says "unknown".
inline std::string mode_key(const std::string& mode) {
  for (const char* known : {"power_on", "standby", "line", "battery", "fault", "power_saving", "shutdown", "bypass", "charging", "hybrid", "eco", "battery_test"})
    if (mode == known) return "mode_" + mode;
  return "mode_unknown";
}

// The output current of an inverter; one worked out from apparent power and voltage carries the "about" sign.
inline std::string format_current(const Current& current) {
  if (!current.amps) return "--";
  return std::string(current.computed ? "\xE2\x89\x88 " : "") + format_number(*current.amps, 1) + " A";
}

inline const char* flow_key(const Reading& watts) {
  if (!watts) return "idle";
  if (*watts > 20.0) return "charging";
  if (*watts < -20.0) return "discharging";
  return "idle";
}

inline const char* block_key(WriteBlock block) {
  switch (block) {
    case WriteBlock::kNotFromScreen: return "block_not_from_screen";
    case WriteBlock::kSwitchOff: return "block_switch_off";
    case WriteBlock::kServerOff: return "block_server_off";
    case WriteBlock::kNoPermission: return "block_no_permission";
    case WriteBlock::kAccountNoPin: return "block_account_no_pin";
    case WriteBlock::kNoServer: return "block_no_server";
    case WriteBlock::kOldData: return "block_old_data";
    case WriteBlock::kExample: return "block_example";
    case WriteBlock::kNoPin: return "block_no_pin";
    default: return "";
  }
}

namespace detail {

inline void add_module_alarms(std::vector<AlarmItem>& out, const std::string& device, const Module& module, const Thresholds& limits) {
  if (!module.present) {
    out.push_back({Level::kWarn, module.absent ? "module_silent" : "module_missing", device, module.n, 0, ""});
    return;
  }
  // what the battery itself says: the cells its electronics do not read, then each state that is not normal
  for (const int cell : module.cells_unread) out.push_back({Level::kFault, "bms_fault", device, module.n, cell + 1, "0 V"});
  for (const int cell : module.soh_abnormal) out.push_back({Level::kWarn, "soh_bad", device, module.n, cell + 1, ""});
  for (const BatteryState& state : module.states) {
    const Level level = state_level(state);
    out.push_back({level, level == Level::kFault ? "bms_fault" : level == Level::kAlarm ? "bms_protect" : "bms_notice", device, module.n, state.cell + 1, state.column + " " + state.word});
  }
  if (!module.left_out.empty()) {
    std::string names;
    for (const std::string& name : module.left_out) names += (names.empty() ? "" : ", ") + name;
    out.push_back({Level::kWarn, "left_out", device, module.n, 0, names});
  }
  for (std::size_t c = 0; c < module.cells_v.size(); ++c) {
    const double volts = module.cells_v[c];
    if (is_unread(module.cells_unread, c) || cell_level(volts, limits) != Level::kAlarm) continue;
    out.push_back({Level::kAlarm, volts >= limits.cell_high_v ? "cell_high" : "cell_low", device, module.n, static_cast<int>(c) + 1, format_number(volts, 3) + " V",
                   format_number(volts >= limits.cell_high_v ? limits.cell_high_v : limits.cell_low_v, 3) + " V"});
  }
  const std::optional<CellStats> stats = cell_stats(module.cells_v, module.cells_unread);
  if (stats && stats->delta_mv >= limits.spread_warn_mv) out.push_back({Level::kWarn, "spread_high", device, module.n, 0, format_number(stats->delta_mv, 0) + " mV", format_number(limits.spread_warn_mv, 0) + " mV"});
  if (module.soc_percent && *module.soc_percent <= limits.soc_low_percent) out.push_back({Level::kWarn, "charge_low", device, module.n, 0, format_percent(module.soc_percent), format_number(limits.soc_low_percent, 0) + " %"});
  if (const std::optional<double> out_of = temperature_out(module, limits))
    out.push_back({Level::kAlarm, "temp_out", device, module.n, 0, format_number(*out_of, 1) + " °C", format_number(*out_of >= limits.temp_high_c ? limits.temp_high_c : limits.temp_low_c, 0) + " °C"});
}

}  // namespace detail

// The alarms of one answer, the worst first and otherwise in the order of the equipment. A silent device says only that it is silent: its old figures raise nothing new.
inline std::vector<AlarmItem> alarms_of(const Snapshot& snapshot, const Thresholds& limits) {
  std::vector<AlarmItem> out;
  for (const Battery& battery : snapshot.batteries) {
    const std::string device = battery.node + "/" + battery.device;
    if (battery.stale) {
      out.push_back({Level::kWarn, "device_old", device, 0, 0, ""});
      // the alarm or protection the list (or the last reading) told is not dropped because the figures are old
      if (battery.alarm || battery.protecting) out.push_back({Level::kAlarm, "battery_alarm", device, 0, 0, ""});
      continue;
    }
    const std::size_t before = out.size();
    for (const Module& module : battery.stack) detail::add_module_alarms(out, device, module, limits);
    if (battery.soc_percent && *battery.soc_percent <= limits.soc_low_percent) out.push_back({Level::kWarn, "charge_low", device, 0, 0, format_percent(battery.soc_percent), format_number(limits.soc_low_percent, 0) + " %"});
    // the battery's own alarm is listed when nothing above already says what is wrong
    const bool said = std::any_of(out.begin() + static_cast<std::ptrdiff_t>(before), out.end(), [](const AlarmItem& item) { return item.level >= Level::kAlarm; });
    if ((battery.alarm || battery.protecting) && !said) out.push_back({Level::kAlarm, "battery_alarm", device, 0, 0, ""});
  }
  for (const Inverter& inverter : snapshot.inverters) {
    const std::string device = inverter.node + "/" + inverter.device;
    if (inverter.stale) {
      out.push_back({Level::kWarn, "device_old", device, 0, 0, ""});
      continue;
    }
    if (inverter.mode == "fault") out.push_back({Level::kAlarm, "inverter_fault", device, 0, 0, ""});
    for (const std::string& warning : inverter.warnings) out.push_back({Level::kWarn, "inverter_warning", device, 0, 0, warning});
  }
  std::stable_sort(out.begin(), out.end(), [](const AlarmItem& a, const AlarmItem& b) { return static_cast<int>(a.level) > static_cast<int>(b.level); });
  return out;
}

// ---- the counters of a battery, as Studio lists them in the detail of a module ----
// A counter of protections and errors: a value above zero is worth a look (the same list the server tells a rise of).
inline bool severe_counter(const std::string& name) {
  static const char* const kSevere[] = {"lifealarm_times", "bat_ov_times", "bat_hv_times", "bat_uv_times", "input_ov_times", "pwr_ov_times", "pwr_hv_times", "pwr_uv_times",
                                        "coc_times", "coc2_times", "doc_times", "doc2_times", "sc_times", "cot_times", "dot_times", "bmicerr_times", "system_error_times"};
  for (const char* known : kSevere)
    if (name == known) return true;
  return false;
}

struct CounterLine {
  std::string name, label;   // the name as the battery sends it, and as its console prints it ("Bat OV Times")
  double value = 0;
  bool severe = false;       // one of the counters of protections and errors
  bool raised = false;       // severe and above zero
};

// "bat_ov_times" as "Bat OV Times": the words of the console, with the abbreviations of the makers in capitals.
inline std::string counter_label(const std::string& name) {
  static const char* const kAcronyms[] = {"ov", "hv", "lv", "uv", "coc", "coc2", "doc", "doc2", "sc", "coca", "doca", "cot", "cut", "dot", "dut", "cht", "clt", "dht", "dlt", "ht", "lt", "slp", "rv", "bmicerr"};
  std::string out, word;
  const auto flush = [&] {
    if (word.empty()) return;
    bool acronym = false;
    for (const char* known : kAcronyms)
      if (word == known) acronym = true;
    for (char& c : word) c = acronym ? static_cast<char>(c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c) : c;
    if (!acronym && word[0] >= 'a' && word[0] <= 'z') word[0] = static_cast<char>(word[0] - 'a' + 'A');
    out += (out.empty() ? "" : " ") + word;
    word.clear();
  };
  for (const char c : name) {
    if (c == '_') flush();
    else word += c;
  }
  flush();
  return out;
}

// The counters of a module, the severe ones first and then by name, as Studio lists them.
inline std::vector<CounterLine> counter_lines(const std::vector<std::pair<std::string, double>>& counters) {
  std::vector<CounterLine> out;
  for (const auto& counter : counters) {
    const bool severe = severe_counter(counter.first);
    out.push_back({counter.first, counter_label(counter.first), counter.second, severe, severe && counter.second > 0});
  }
  std::stable_sort(out.begin(), out.end(), [](const CounterLine& a, const CounterLine& b) { return a.severe != b.severe ? a.severe : a.name < b.name; });
  return out;
}

// How high the bar of a cell is drawn, from 0 to 1, between the two voltages of the scale.
inline double cell_bar(double volts, double lowest = 2.80, double highest = 3.70) {
  const double share = (volts - lowest) / (highest - lowest);
  return share < 0 ? 0 : share > 1 ? 1 : share;
}

}  // namespace armor::solarhmi
