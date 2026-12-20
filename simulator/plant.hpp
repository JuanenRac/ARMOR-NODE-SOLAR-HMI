// ARMOR-NODE-SOLAR-HMI simulator - a made-up installation (one stack of four modules of fifteen cells and one inverter) that answers as ARMOR-SERVER would, in a few scenarios.
// The same scenario and step give the same text on every computer. No real equipment is behind any of these figures.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "json.hpp"

namespace armor::solarhmi::sim {

enum class Scenario { kNormal, kLowCharge, kCellHigh, kInverterFault, kNodeSilent, kBmsFault };

struct Named {
  Scenario scenario;
  const char* name;
};

inline constexpr Named kScenarios[] = {{Scenario::kNormal, "normal"},
                                       {Scenario::kLowCharge, "low-charge"},
                                       {Scenario::kCellHigh, "cell-high"},
                                       {Scenario::kInverterFault, "inverter-fault"},
                                       {Scenario::kNodeSilent, "node-silent"},
                                       {Scenario::kBmsFault, "bms-fault"}};

constexpr int kModules = 4;
constexpr int kCells = 15;
constexpr double kModuleAh = 74.0;

inline bool scenario_named(std::string_view name, Scenario& out) {
  for (const Named& known : kScenarios)
    if (name == known.name) { out = known.scenario; return true; }
  return false;
}

// A small repeatable generator: a value from -3 to 3.
inline int jitter(std::uint32_t seed) {
  std::uint32_t x = seed * 2654435761u + 12345u;
  x ^= x >> 13;
  return static_cast<int>(x % 7u) - 3;
}

inline std::string server_answer(Scenario scenario, std::uint32_t step = 0) {
  const bool silent = scenario == Scenario::kNodeSilent;
  const bool low = scenario == Scenario::kLowCharge;
  const bool fault = scenario == Scenario::kInverterFault;
  const int soc = low ? 12 : 76;
  const double base_cell = low ? 3.150 : 3.310;
  const double current = low ? -18.0 : 12.5;
  const long long stamp = 1000LL * (static_cast<long long>(step) + 1);

  double cells[kModules][kCells];
  double cell_min = 10, cell_max = 0, module_v[kModules];
  for (int m = 0; m < kModules; ++m) {
    module_v[m] = 0;
    for (int c = 0; c < kCells; ++c) {
      double volts = base_cell + 0.002 * jitter(step * 97u + static_cast<std::uint32_t>(m * kCells + c));
      if (scenario == Scenario::kCellHigh && m == 1 && c == 6) volts = 3.640;
      const bool unread = scenario == Scenario::kBmsFault && m == 2 && c >= 3 && c <= 5;   // three cells the electronics do not read
      cells[m][c] = unread ? 0.0 : volts;
      module_v[m] += volts;
      if (volts < cell_min) cell_min = volts;
      if (volts > cell_max) cell_max = volts;
    }
  }
  const double stack_v = (module_v[0] + module_v[1] + module_v[2] + module_v[3]) / kModules;
  const double full_ah = kModuleAh * kModules;
  const double left_ah = full_ah * soc / 100.0;
  const double energy = left_ah * stack_v / 1000.0;
  const double pv = fault || low ? 0.0 : 1850.0;
  const double load = fault ? 0.0 : 640.0;

  json::Writer out;
  out.begin_object().key("devices").begin_array();

  out.begin_object().field("node_id", "solar-sim").field("device", "inverter-1").field("kind", "inverter");
  out.field("stale", silent).field("example", false).field("received_at", "1970-01-01T00:00:00.000Z");
  out.key("reading").begin_object().field("kind", "inverter").field("node_id", "solar-sim").field("device", "inverter-1").field("timestamp_ms", stamp);
  out.field("mode", fault ? "fault" : "battery");
  out.key("grid_v").number(0.0, 1).key("grid_hz").number(0.0, 1).key("out_v").number(fault ? 0.0 : 230.1, 1).key("out_hz").number(fault ? 0.0 : 50.0, 1);
  out.key("out_va").number(load, 0).key("out_w").number(load, 0).key("load_percent").number(load / 50.0, 0);
  out.key("battery_v").number(stack_v, 2).key("battery_a").number(current, 1).key("battery_percent").number(soc, 0);
  out.field("firmware", "00072.40");
  out.key("ratings").begin_object().field("out_rating_va", 5000).field("out_rating_w", 5000).field("battery_rating_v", 48).field("battery_type", "user").field("output_priority", "solar_first").end_object();
  out.key("pv_v").number(pv > 0 ? 312.0 : 0.0, 1).key("pv_a").number(pv > 0 ? pv * 0.65 / 312.0 : 0.0, 1).key("pv_w").number(pv, 0);   // two inputs: pv_w is their sum
  out.key("pv2_v").number(pv > 0 ? 248.0 : 0.0, 1).key("pv2_a").number(pv > 0 ? pv * 0.35 / 248.0 : 0.0, 1).key("pv2_w").number(pv * 0.35, 0);
  out.key("energy").begin_object().field("pv_today_wh", 8400).field("load_today_wh", 5200).end_object();
  out.key("heatsink_c").number(fault ? 88.0 : 41.0, 0);
  out.field("ac_charging", false).field("pv_charging", pv > 0).field("load_on", !fault);
  out.field("manufacturer", "Voltronic").field("manufacturer_source", "deduced");
  out.key("warnings").begin_array();
  if (fault) out.string("over_temperature");
  out.end_array().end_object().end_object();

  out.begin_object().field("node_id", "solar-sim").field("device", "stack-1").field("kind", "battery");
  out.field("stale", silent).field("example", false).field("received_at", "1970-01-01T00:00:00.000Z");
  out.key("reading").begin_object().field("kind", "battery").field("node_id", "solar-sim").field("device", "stack-1").field("timestamp_ms", stamp);
  out.field("modules", kModules).field("state", current < 0 ? "discharging" : "charging");
  out.field("manufacturer", "Pylontech").field("manufacturer_source", "reported");
  out.key("voltage_v").number(stack_v, 2).key("current_a").number(current, 1);
  out.key("temperature_min_c").number(21.0, 1).key("temperature_max_c").number(24.5, 1);
  out.key("cell_min_v").number(cell_min, 3).key("cell_max_v").number(cell_max, 3);
  out.field("soc_percent", soc).field("alarm", scenario == Scenario::kCellHigh);
  out.key("capacity_ah").number(left_ah, 1).key("full_capacity_ah").number(full_ah, 1).key("energy_kwh").number(energy, 2);
  out.key("stack").begin_array();
  for (int m = 0; m < kModules; ++m) {
    out.begin_object().field("n", m + 1).field("present", true);
    out.key("voltage_v").number(module_v[m], 3).key("current_a").number(current / kModules, 2).key("temperature_c").number(21.0 + m, 1);
    out.field("soc_percent", soc).field("state", current < 0 ? "Dischg" : "Charge");
    out.key("cells_v").begin_array();
    for (int c = 0; c < kCells; ++c) out.number(cells[m][c], 3);
    out.end_array();
    if (scenario == Scenario::kBmsFault && m == 2) {
      out.key("cells_unread").begin_array().number(3, 0).number(4, 0).number(5, 0).end_array();
      out.key("flags").begin_array();
      out.begin_object().field("column", "voltage").field("word", "UV").field("cell", 3).end_object();
      out.begin_object().field("column", "voltage").field("word", "High").end_object();
      out.end_array();
    }
    if (scenario == Scenario::kBmsFault && m == 3) out.key("left_out").begin_array().string("current").end_array();
    // what the detail page tells of a module (the fields a wall screen is given besides its cells)
    out.field("model", "US2000C");
    out.key("capacity_ah").number(kModuleAh * soc / 100.0, 1).key("full_capacity_ah").number(kModuleAh, 1);
    out.field("cycles", 312 + 7 * m).field("health_percent", 96 - m);
    out.key("temperatures_c").begin_array().number(21.0 + m, 1).number(22.0 + m, 1).number(21.5 + m, 1).end_array();
    out.field("serial", "SIM0000000000001").field("board", "SIM-BMS").field("board_version", "V10R04").field("main_soft_version", "B66.6.0").field("soft_version", "V1.3").field("boot_version", "V1.0");
    out.field("comm_version", "V2.4").field("release_date", "20-06-28").field("specification", "48V/50AH").field("cell_count", kCells).field("max_charge_a", 50).field("max_discharge_a", 100);
    out.field("console_baud", 115200);
    if (scenario == Scenario::kBmsFault && m == 1) out.key("soh_abnormal").begin_array().number(6, 0).end_array();
    out.key("counters").begin_object();
    out.field("bat_ov_times", 0).field("bat_uv_times", scenario == Scenario::kBmsFault && m == 2 ? 2 : 0).field("coc_times", 0).field("doc_times", 0);
    out.field("charge_cnt", 4180 + m).field("discharge_cnt", 4175 + m);
    out.end_object();
    out.end_object();
  }
  out.end_array().end_object();
  // what the server saw of the cells today and the newest entries of the batteries' logs
  out.key("day_cells").begin_object().key("modules").begin_array().begin_object().field("n", 3);
  out.key("min").begin_object().key("v").number(3.102, 3).field("cell", 4).end_object().key("max").begin_object().key("v").number(3.441, 3).field("cell", 11).end_object();
  out.key("delta_v").number(0.068, 3).end_object().end_array().end_object();
  out.key("events").begin_array().begin_object().field("n", 3).key("event").begin_object().field("index", 12).field("time", "26-01-01 10:00:00").field("base_state", "Charge").field("voltage_state", "Normal").end_object().end_object().end_array();
  out.key("registration").begin_object().field("model", "pylontech-us2000").field("connection", "rs232").end_object();
  out.end_object();

  out.end_array().key("totals").begin_object();
  out.field("inverters", 1).field("batteries", 1).field("stale", silent ? 2 : 0);
  out.key("pv_w").number(silent ? 0.0 : pv, 0).key("load_w").number(silent ? 0.0 : load, 0);
  if (silent) {
    out.key("battery_w").null().key("soc_percent").null().key("energy_kwh").null();
  } else {
    out.key("battery_w").number(stack_v * current, 0).field("soc_percent", soc).key("energy_kwh").number(energy, 2);
  }
  out.end_object().end_object();
  return out.str();
}

// The same for the inverter of the made-up installation: the panels and the load over the last `minutes`.
inline std::string inverter_history_answer(int minutes, std::int64_t end_ms = 1700000000000LL, int points = 96) {
  json::Writer out;
  out.begin_object().field("node_id", "solar-sim").field("device", "inverter-1").field("kind", "inverter").field("minutes", minutes).key("samples").begin_array();
  for (int i = 0; i < points; ++i) {
    const double share = static_cast<double>(i) / static_cast<double>(points - 1);
    const double sun = share < 0.5 ? share * 2.0 : (1.0 - share) * 2.0;
    out.begin_object().field("t", static_cast<long long>(end_ms - static_cast<std::int64_t>((1.0 - share) * minutes * 60000.0)));
    out.key("pv_w").number(2400.0 * sun, 0).key("pv2_w").number(900.0 * sun * share, 0).key("out_w").number(600.0 + 300.0 * ((i / 8) % 2), 0).key("battery_v").number(50.0 + 3.0 * sun, 2).key("battery_a").number(30.0 * sun - 12.0, 1);
    out.key("battery_percent").number(55.0 + 30.0 * share, 0).key("grid_v").number(229.0 + (i % 5), 0).field("mode", "battery").end_object();
  }
  out.end_array().end_object();
  return out.str();
}

// The answer of GET /api/v1/panel/solar/history for the stack of the made-up installation: `points` samples evenly spread over the last `minutes`, the newest at `end_ms`, as a day of
// charging in the sun and discharging at night. The scenario "node-silent" leaves a stretch of the middle without samples, as a node that was off would.
constexpr std::int64_t kHistoryEndMs = 1800000000000LL;   // the made-up "now"

inline std::string history_answer(Scenario scenario, int minutes, std::uint32_t points = 96, std::int64_t end_ms = kHistoryEndMs) {
  const double pi = 3.14159265358979323846;
  json::Writer out;
  out.begin_object().field("node_id", "solar-sim").field("device", "stack-1").field("kind", "battery").field("minutes", minutes).key("samples").begin_array();
  for (std::uint32_t i = 0; i < points; ++i) {
    if (scenario == Scenario::kNodeSilent && i >= points * 4 / 10 && i < points * 6 / 10) continue;
    const double frac = points > 1 ? static_cast<double>(i) / static_cast<double>(points - 1) : 1.0;
    const double soc = scenario == Scenario::kLowCharge ? 12.0 + 6.0 * std::sin(pi * frac) : 40.0 + 45.0 * std::sin(pi * frac);
    const double current = 28.0 * std::cos(2.0 * pi * frac) - (scenario == Scenario::kLowCharge ? 14.0 : 0.0);
    const double volts = 49.4 + soc * 0.04 + current * 0.01;
    const double average = volts / kCells;
    const double high = average + 0.008 + 0.0004 * jitter(i * 31u), low = average - 0.012 + 0.0004 * jitter(i * 17u);
    const long long t = end_ms - static_cast<long long>((1.0 - frac) * minutes * 60000.0);
    out.begin_object().field("t", t).field("modules", kModules);
    out.key("soc_percent").number(soc, 0).key("voltage_v").number(volts, 2).key("current_a").number(current, 1);
    out.key("temperature_max_c").number(23.0 + 3.0 * std::sin(pi * frac), 1);
    out.key("cell_min_v").number(low, 3).key("cell_max_v").number(high, 3);
    out.end_object();
  }
  out.end_array().end_object();
  return out.str();
}

// The answer of GET /api/v1/panel/solar/history with `module` for one battery of the stack of the made-up installation: the voltage of each of its fifteen cells ("cell1" ...), the
// temperature of the battery and what the server derives from them, `points` samples over the last `minutes`. In the scenario "low-charge" the seventh cell sags below the limit in
// the last fifth of the window, so that the chart of a cell with a fault is drawn; "node-silent" leaves a stretch of the middle without samples.
inline std::string cell_history_answer(Scenario scenario, int module, int minutes, std::uint32_t points = 96, std::int64_t end_ms = kHistoryEndMs) {
  const double pi = 3.14159265358979323846;
  json::Writer out;
  out.begin_object().field("node_id", "solar-sim").field("device", "stack-1").field("kind", "battery").field("minutes", minutes).field("module", module).key("samples").begin_array();
  for (std::uint32_t i = 0; i < points; ++i) {
    if (scenario == Scenario::kNodeSilent && i >= points * 4 / 10 && i < points * 6 / 10) continue;
    const double frac = points > 1 ? static_cast<double>(i) / static_cast<double>(points - 1) : 1.0;
    const double soc = scenario == Scenario::kLowCharge ? 12.0 + 6.0 * std::sin(pi * frac) : 40.0 + 45.0 * std::sin(pi * frac);
    const double current = 28.0 * std::cos(2.0 * pi * frac) - (scenario == Scenario::kLowCharge ? 14.0 : 0.0);
    const double average = (49.4 + soc * 0.04 + current * 0.01) / kCells;
    const long long t = end_ms - static_cast<long long>((1.0 - frac) * minutes * 60000.0);
    out.begin_object().field("t", t);
    double low = 10, high = 0;
    double volts[kCells];
    for (int c = 1; c <= kCells; ++c) {
      double value = average + 0.0008 * jitter(i * 31u + static_cast<std::uint32_t>(c * 13 + module)) + 0.002 * ((c * 5 + module) % 4 - 1);
      if (scenario == Scenario::kLowCharge && c == 7 && frac > 0.8) value -= 0.50 * (frac - 0.8) / 0.2;   // the cell that gives way
      volts[c - 1] = value;
      low = std::min(low, value);
      high = std::max(high, value);
    }
    out.key("voltage_v").number(average * kCells, 2).key("current_a").number(current, 1).key("soc_percent").number(soc, 0).key("temperature_c").number(23.0 + 3.0 * std::sin(pi * frac) + 0.2 * module, 1);
    out.key("cell_min_v").number(low, 3).key("cell_max_v").number(high, 3).key("delta_mv").number(std::round((high - low) * 1000.0), 0);
    for (int c = 1; c <= kCells; ++c) out.key("cell" + std::to_string(c)).number(volts[c - 1], 3);
    out.end_object();
  }
  out.end_array().end_object();
  return out.str();
}

}  // namespace armor::solarhmi::sim
