// ARMOR-NODE-SOLAR-HMI - the demonstration mode (setting `demo`, off by default): a made-up installation that changes with time, so that the pages can be looked at with no server and no
// Wi-Fi. No equipment is behind any figure; it is read by the same reader as the answer of a server, it is never stored and never sent anywhere, and while the mode is on the link to the
// server is not started, so it never mixes with real readings. The screen and the web pages say DEMO all the time.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "energy_data.hpp"
#include "history_data.hpp"
#include "json.hpp"
#include "notices_data.hpp"
#include "solar_data.hpp"
#include "solar_view.hpp"
#include "web_board.hpp"

namespace armor::solarhmi::demo {

constexpr const char* kNode = "demo";
constexpr const char* kSecondNode = "demo-2";   // a second node that drops out for a while, so that a node out of reach can be seen
constexpr double kGridIdleW = 30;   // within this the grid is idle, as the node tells it with its default threshold
constexpr int kStepS = 2;       // a new reading every two seconds
constexpr int kCycleS = 140;    // one turn through every phase
constexpr int kCells = 15;
constexpr int kMostCells = 16;
constexpr double kModuleAh = 74.0;

enum class Phase { kCharging, kBalancing, kDischarging, kResting, kWarning, kAlarm, kOldData };

inline Phase phase_at(std::uint32_t seconds) {
  const std::uint32_t t = seconds % kCycleS;
  if (t < 20) return Phase::kCharging;
  if (t < 35) return Phase::kBalancing;
  if (t < 60) return Phase::kDischarging;
  if (t < 75) return Phase::kResting;
  if (t < 95) return Phase::kWarning;
  if (t < 115) return Phase::kAlarm;
  return Phase::kOldData;
}

// The modes the second inverter of the demonstration walks through, ten seconds each: `mode` and, where the unit says more, its finer word.
struct DemoMode {
  const char* mode;
  const char* reported;
};
constexpr DemoMode kModes[] = {{"line", ""},     {"line", "bypass"},        {"line", "charging"}, {"line", "hybrid"},  {"battery", ""},  {"power_saving", "eco"},
                               {"battery", "battery_test"}, {"standby", ""}, {"power_saving", ""},  {"power_on", ""},    {"fault", ""},    {"shutdown", ""}};
constexpr int kModeS = 10;

inline DemoMode mode_at(std::uint32_t seconds) { return kModes[(seconds % kCycleS) / kModeS % (sizeof kModes / sizeof kModes[0])]; }

namespace detail {

struct Stack {
  const char* device;
  const char* model;
  const char* maker;
  int modules;
  int cells;          // in series in each module
  const char* node;
  const char* family;  // the Pylontech family the shared rules tell from the serial; nullptr: not a Pylontech
  const char* part;    // its chip
  const char* board;   // its board, when the rules tell it
};
// two US banks with the N32G455VEL7, an UP2500 with the STM32F107, and a JK BMS of 16 cells on the second node (DEMO)
constexpr Stack kStacks[] = {{"battery-1", "US2000C", "Pylontech", 4, 15, kNode, "us_c", "N32G455VEL7", "MMCB_US04_V21R02"},
                             {"battery-2", "US3000C", "Pylontech", 3, 15, kNode, "us_c", "N32G455VEL7", "MMCB_US04_V21R02"},
                             {"battery-3", "UP2500", "Pylontech", 2, 15, kNode, "up", "STM32F107", nullptr},
                             {"battery-4", "JK-B2A24S15P", "JK", 1, 16, kSecondNode, nullptr, nullptr, nullptr}};
constexpr int kStackCount = static_cast<int>(sizeof kStacks / sizeof kStacks[0]);

// The second node is out of reach while the batteries rest: everything it gave is old.
inline bool second_node_out(Phase phase) { return phase == Phase::kResting; }

// The way the power goes at the grid, as the node tells it.
inline const char* grid_direction(double grid_w) { return grid_w > kGridIdleW ? "import" : grid_w < -kGridIdleW ? "export" : "idle"; }

inline double wave(std::uint32_t seconds, double period, double shift = 0.0) { return std::sin(6.283185307179586 * (static_cast<double>(seconds) / period) + shift); }

inline double current_of(Phase phase, std::uint32_t seconds) {
  switch (phase) {
    case Phase::kCharging: return 22.0 + 6.0 * wave(seconds, 17);
    case Phase::kBalancing: return 6.0 + wave(seconds, 13);
    case Phase::kDischarging: return -18.0 - 7.0 * wave(seconds, 19);
    case Phase::kResting: return 0.0;
    case Phase::kWarning: return -9.0 - 2.0 * wave(seconds, 11);
    case Phase::kAlarm: return 14.0 + 3.0 * wave(seconds, 11);
    case Phase::kOldData: return 12.0;
  }
  return 0.0;
}

struct Totals {
  double battery_w = 0, soc = 0, energy_kwh = 0;
  int batteries = 0, stale = 0;
};

inline void stack_entry(json::Writer& out, const Stack& stack, int index, std::uint32_t seconds, Totals& totals) {
  const Phase phase = phase_at(seconds);
  // one of the banks stops answering at the end of the turn; the second node is out of reach while the batteries rest
  const bool stale = (phase == Phase::kOldData && index == 1) || (std::string_view(stack.node) == kSecondNode && second_node_out(phase));
  const double current = current_of(phase, seconds + static_cast<std::uint32_t>(index) * 3);
  const int soc = static_cast<int>(std::lround(62.0 - index * 9.0 + 22.0 * wave(seconds, kCycleS, -1.2)));
  const double base = 3.220 + 0.0016 * soc + current * 0.0008;
  double volts_sum = 0;
  double cells[4][kMostCells];
  double module_v[4] = {0, 0, 0, 0};
  for (int m = 0; m < stack.modules; ++m) {
    for (int c = 0; c < stack.cells; ++c) {
      double v = base + 0.003 * wave(seconds, 9, c * 1.7 + m * 2.9 + index);
      if (index == 0 && m == 1 && c == 6 && phase == Phase::kWarning) v += 0.135;   // the cells spread apart
      if (index == 0 && m == 1 && c == 6 && phase == Phase::kAlarm) v = 3.640;      // one cell too high
      cells[m][c] = v;
      module_v[m] += v;
    }
    volts_sum += module_v[m];
  }
  const double stack_v = volts_sum / stack.modules;
  const double full_ah = kModuleAh * stack.modules;
  const double left_ah = full_ah * soc / 100.0;
  const double energy = left_ah * stack_v / 1000.0;
  const bool alarm = index == 0 && phase == Phase::kAlarm;

  out.begin_object().field("node_id", stack.node).field("device", stack.device).field("kind", "battery").field("stale", stale).field("example", true);
  out.key("reading").begin_object().field("kind", "battery").field("modules", stack.modules).field("model", stack.model);
  out.field("state", current > 0.5 ? "charging" : current < -0.5 ? "discharging" : "idle").field("manufacturer", stack.maker).field("manufacturer_source", "reported");
  out.key("voltage_v").number(stack_v, 2).key("current_a").number(current, 1).key("power_w").number(stack_v * current, 0);
  out.field("soc_percent", soc).field("alarm", alarm);
  out.key("balancing").number(phase == Phase::kBalancing ? 3.0 : 0.0, 0);
  out.key("capacity_ah").number(left_ah, 1).key("full_capacity_ah").number(full_ah, 1).key("energy_kwh").number(energy, 2);
  out.key("stack").begin_array();
  for (int m = 0; m < stack.modules; ++m) {
    out.begin_object().field("n", m + 1).field("present", true).field("model", stack.model);
    // what a Pylontech says of itself, for its label on the web page (DEMO: made-up serial numbers and versions, on the console port of its bank)
    if (stack.family != nullptr)
      out.field("serial", "DEMO0" + std::to_string(index + 1) + "E20C300" + std::to_string(m + 1)).field("soft_version", "V2.8").field("chip", stack.part).field("console_port", index + 1);
    out.key("voltage_v").number(module_v[m], 3).key("current_a").number(current / stack.modules, 2).key("temperature_c").number(21.0 + m + 1.5 * wave(seconds, 60, m), 1);
    out.field("soc_percent", soc).field("state", current > 0.5 ? "Charge" : current < -0.5 ? "Dischg" : "Idle");
    out.key("temperatures_c").begin_array();
    for (int sensor = 0; sensor < 3; ++sensor) out.number(20.5 + m + 0.7 * sensor, 1);
    out.end_array();
    // every sensor with what it measures, as a Pylontech console tells them (DEMO): the board, each group of five cells and the transistors; one group runs hot in the warning
    const bool hot_group = index == 0 && m == 1 && phase == Phase::kWarning;
    out.key("temperature_low_c").number(20.5 + m, 1).key("temperature_high_c").number(hot_group ? 47.0 : 21.9 + m, 1);
    out.key("temperature_sensors").begin_array();
    out.begin_object().field("kind", "bms").key("c").number(23.0 + m, 1).field("state", "Normal").end_object();
    const char* const groups[] = {"1-5", "6-10", "11-15"};
    for (int g = 0; g < 3; ++g) {
      const bool hot = hot_group && g == 2;
      out.begin_object().field("kind", "cells").field("label", groups[g]).key("c").number(hot ? 47.0 : 20.5 + m + 0.7 * g, 1).field("state", hot ? "High" : "Normal").end_object();
    }
    out.begin_object().field("kind", "mos").key("c").number(26.0 + m, 1).end_object();
    out.end_array();
    // what the shared rules tell from the model and the serial number of a Pylontech (DEMO)
    if (stack.family != nullptr) {
      out.key("hardware").begin_object().field("source", "deduced_serial").field("year", 2021 + m % 3).field("plant", "K").field("revision", "C3");
      if (stack.board != nullptr) out.field("board", stack.board);
      out.field("cells_series", stack.cells).field("family", stack.family).field("part", stack.part).end_object();
    }
    out.key("cells_v").begin_array();
    for (int c = 0; c < stack.cells; ++c) out.number(cells[m][c], 3);
    out.end_array();
    out.key("cells_balancing").begin_array();
    if (phase == Phase::kBalancing && m == index) out.number(2, 0).number(7, 0).number(11, 0);
    out.end_array();
    out.key("capacity_ah").number(kModuleAh * soc / 100.0, 1).key("full_capacity_ah").number(kModuleAh, 1);
    out.field("cycles", 300 + 11 * m + 40 * index).field("health_percent", 97 - m - index);
    out.end_object();
  }
  out.end_array();
  if (index == 1) out.key("mix_notes").begin_array().string("master_older").end_array();   // DEMO: the second bank has an older master
  out.end_object().end_object();

  totals.batteries += 1;
  if (stale) {
    totals.stale += 1;
    return;
  }
  totals.battery_w += stack_v * current;
  totals.soc += soc;
  totals.energy_kwh += energy;
}

}  // namespace detail

// The text of an answer of the server for the moment `seconds`.
inline std::string answer(std::uint32_t seconds) {
  const Phase phase = phase_at(seconds);
  // The first inverter has two panel inputs and goes through every way the house is fed: sun, grid (bypass), sun and battery, battery alone. The second has one and stays on the grid.
  const bool dim = phase == Phase::kDischarging;      // little sun and the battery giving: sun and battery
  const bool night = phase == Phase::kWarning;        // no sun at all: battery alone
  const bool bypass = phase == Phase::kBalancing || phase == Phase::kResting;
  const double pv = night ? 0.0 : dim ? 380.0 + 90.0 * detail::wave(seconds, 23) : phase == Phase::kResting ? 620.0 : 2300.0 + 450.0 * detail::wave(seconds, 29);
  const double load = 720.0 + 260.0 * detail::wave(seconds, 37) + (dim ? 900.0 : 0.0);
  const double battery_a = detail::current_of(phase, seconds) * 2.0;
  const double pv_other = night ? 0.0 : 410.0 + 60.0 * detail::wave(seconds, 27);
  const double load_other = 240.0 + 40.0 * detail::wave(seconds, 33);
  detail::Totals totals;
  double totals_grid_w = 0;

  json::Writer out;
  out.begin_object().key("devices").begin_array();
  for (int number = 0; number < 2; ++number) {
    const bool first = number == 0;
    const double unit_pv = first ? pv : pv_other, unit_load = first ? load : load_other;
    const double volts = 312.0 + 6.0 * detail::wave(seconds, 21), volts2 = 246.0 + 5.0 * detail::wave(seconds, 25);
    const double second_w = first ? unit_pv * 0.4 : 0.0, first_w = unit_pv - second_w;
    const bool dark = unit_pv <= 0.0;
    out.begin_object().field("node_id", kNode).field("device", first ? "inverter-1" : "inverter-2").field("kind", "inverter").field("stale", false).field("example", true);
    // the first goes between sun, bypass and battery; the second walks through every mode an inverter can report
    const DemoMode said = first ? (bypass ? DemoMode{"line", "bypass"} : DemoMode{"battery", ""}) : mode_at(seconds);
    const std::string_view now = said.mode;
    const bool output = now != "standby" && now != "power_on" && now != "fault" && now != "shutdown";
    out.key("reading").begin_object().field("kind", "inverter").field("mode", said.mode).field("load_on", output);
    if (*said.reported != '\0') out.field("reported_mode", said.reported);
    out.field("manufacturer", "Voltronic").field("manufacturer_source", "deduced").field("firmware", first ? "00123.45" : "00098.10");
    out.key("grid_v").number(230.0 + 2.0 * detail::wave(seconds, 31), 1).key("grid_hz").number(50.0 + 0.04 * detail::wave(seconds, 18), 2).key("out_v").number(output ? 230.1 : 0.0, 1).key("out_hz").number(output ? 50.0 : 0.0, 1);
    out.key("out_va").number(output ? unit_load * 1.08 : 0.0, 0).key("out_w").number(output ? unit_load : 0.0, 0).key("load_percent").number(output ? unit_load / 50.0 : 0.0, 0);
    out.key("battery_v").number(49.8 + 0.8 * detail::wave(seconds, kCycleS), 2).key("battery_a").number(first ? battery_a : 4.0, 1).key("battery_percent").number(60.0 + 20.0 * detail::wave(seconds, kCycleS, -1.2), 0);
    out.key("pv_v").number(dark ? 0.0 : volts, 1).key("pv_a").number(dark ? 0.0 : first_w / volts, 1).key("pv_w").number(unit_pv, 0);
    if (first) out.key("pv2_v").number(dark ? 0.0 : volts2, 1).key("pv2_a").number(dark ? 0.0 : second_w / volts2, 1).key("pv2_w").number(second_w, 0);
    out.key("heatsink_c").number(first && phase == Phase::kWarning ? 71.0 : 42.0 + 3.0 * detail::wave(seconds, 41), 0);
    // what each unit measures of the grid and its own output current (DEMO): the first feeds the grid while the sun gives more than the house takes, both take from it in bypass
    const double grid_w = first ? (bypass ? unit_load : (unit_pv > unit_load ? -(unit_pv - unit_load) * 0.5 : 0.0)) : unit_load;
    out.key("grid_w").number(grid_w, 0).key("grid_a").number(std::fabs(grid_w) / 230.0, 1).field("grid_direction", detail::grid_direction(grid_w));
    if (output) out.key("out_a").number(unit_load / 230.1, 1);
    totals_grid_w += grid_w;
    out.field("pv_energy_total_wh", first ? 4210000 : 1180000);
    out.key("energy").begin_object().field("pv_today_wh", static_cast<long long>((first ? 8200 : 2100) + seconds % 3600)).field("load_today_wh", static_cast<long long>((first ? 5100 : 1300) + seconds % 3600 / 2)).field("load_total_wh", first ? 3980000 : 900000).end_object();
    out.key("ratings").begin_object().field("output_priority", first ? "sbu" : "utility_first").field("charger_priority", first ? "solar_first" : "solar_and_utility").end_object();
    out.key("warnings").begin_array();
    if (first && phase == Phase::kWarning) out.string("over_temperature");
    out.end_array().end_object().end_object();
  }

  // a Growatt on the second node (DEMO): one panel input, it reports no output priorities; it feeds the grid in full sun, is idle while it rests and takes from it otherwise
  const bool second_out = detail::second_node_out(phase);
  const double pv_growatt = night ? 0.0 : dim ? 150.0 : 1100.0 + 200.0 * detail::wave(seconds, 31);
  const double load_growatt = 380.0 + 70.0 * detail::wave(seconds, 29);
  const double grid_growatt = phase == Phase::kResting ? 12.0 * detail::wave(seconds, 7) : phase == Phase::kCharging ? -(pv_growatt - load_growatt) : load_growatt - pv_growatt * 0.3;
  {
    out.begin_object().field("node_id", kSecondNode).field("device", "inverter-3").field("kind", "inverter").field("stale", second_out).field("example", true);
    out.key("reading").begin_object().field("kind", "inverter").field("mode", "line").field("load_on", true);
    out.field("manufacturer", "Growatt").field("manufacturer_source", "reported").field("model", "SPF 5000 ES").field("firmware", "067.04");
    out.key("grid_v").number(231.0 + 1.5 * detail::wave(seconds, 27), 1).key("grid_hz").number(50.0 + 0.03 * detail::wave(seconds, 16), 2);
    out.key("out_v").number(230.0, 1).key("out_hz").number(50.0, 1).key("out_va").number(load_growatt * 1.05, 0).key("out_w").number(load_growatt, 0).key("load_percent").number(load_growatt / 50.0, 0);
    out.key("battery_v").number(52.6 + 0.4 * detail::wave(seconds, 37), 2).key("battery_a").number(3.0, 1).key("battery_percent").number(71.0, 0);
    out.key("pv_v").number(pv_growatt > 0 ? 286.0 : 0.0, 1).key("pv_a").number(pv_growatt > 0 ? pv_growatt / 286.0 : 0.0, 1).key("pv_w").number(pv_growatt, 0);
    out.key("heatsink_c").number(39.0, 0);
    out.key("grid_w").number(grid_growatt, 0).key("grid_a").number(std::fabs(grid_growatt) / 230.0, 1).field("grid_direction", detail::grid_direction(grid_growatt));
    out.key("warnings").begin_array().end_array().end_object().end_object();
  }
  if (!second_out) totals_grid_w += grid_growatt;

  int index = 0;
  for (const detail::Stack& stack : detail::kStacks) detail::stack_entry(out, stack, index++, seconds, totals);

  const int fresh = totals.batteries - totals.stale;
  out.end_array().key("totals").begin_object().field("inverters", 3).field("batteries", totals.batteries).field("stale", totals.stale + (second_out ? 1 : 0));
  out.key("pv_w").number(pv + pv_other + (second_out ? 0.0 : pv_growatt), 0).key("load_w").number(load + load_other + (second_out ? 0.0 : load_growatt), 0).key("battery_w").number(totals.battery_w, 0).key("grid_w").number(totals_grid_w, 0);
  out.key("soc_percent").number(fresh > 0 ? totals.soc / fresh : 0.0, 0).key("energy_kwh").number(totals.energy_kwh, 2);
  out.end_object().end_object();
  return out.str();
}

inline bool snapshot(std::uint32_t seconds, Snapshot& out) { return read_snapshot(answer(seconds), out) == ReadError::kNone; }

// The battery notices the made-up server would keep (the answer of GET /api/v1/panel/solar/notices): none while all is well, a known one in the warning phase and, in the alarm phase, a new
// one on a module as well. Made up, like the rest of the demonstration.
inline std::string notices_answer(std::uint32_t seconds) {
  const Phase phase = phase_at(seconds);
  const std::string unbalanced = std::string("{\"id\":\"demo-1\",\"code\":\"solar_cells_unbalanced\",\"severity\":\"warning\",\"source\":{\"type\":\"solar\",\"id\":\"") + kNode + "/battery-2\"},\"raised_at\":\"2030-01-01T00:00:00.000Z\",\"acknowledged\":false,\"quiet\":\"known\"}";
  const std::string hot = std::string("{\"id\":\"demo-2\",\"code\":\"solar_battery_hot\",\"severity\":\"high\",\"source\":{\"type\":\"solar\",\"id\":\"") + kNode + "/battery-1\"},\"module\":2,\"raised_at\":\"2030-01-01T00:00:00.000Z\",\"acknowledged\":false,\"quiet\":\"new\"}";
  if (phase == Phase::kWarning) return "{\"notices\":[" + unbalanced + "],\"count\":1,\"omitted\":0}";
  if (phase == Phase::kAlarm) return "{\"notices\":[" + hot + "," + unbalanced + "],\"count\":2,\"omitted\":0}";
  return "{\"notices\":[],\"count\":0,\"omitted\":0}";
}

// In the last part of the turn the server itself seems silent, so that the banner of old data can be seen.
inline Link link_at(std::uint32_t seconds) { return seconds % kCycleS >= 128 ? Link::kStale : Link::kOnline; }

// The radio chip of the demonstration: during the warning and alarm phases it runs the firmware the C6 of the board came with (2.3.2), an older major version than the library of the
// screen, so the warning of the radio can be seen; the rest of the turn it matches. Marked as made up, and never offered for an update (there is no C6 behind it).
inline web::Radio radio_at(std::uint32_t seconds) {
  web::Radio radio;
  radio.host = "3.1.0";
  const Phase phase = phase_at(seconds);
  const bool old_firmware = phase == Phase::kWarning || phase == Phase::kAlarm;
  radio.coprocessor = old_firmware ? "2.3.2" : "3.1.0";
  radio.state = old_firmware ? web::radio_verdict(3, 1, 0, 2, 3, 2) : web::radio_verdict(3, 1, 0, 3, 1, 0);
  radio.image = "3.1.0";
  radio.demo = true;
  return radio;
}

// The text of the history of a device over the last `minutes`, ending now.
inline std::string history_answer(const std::string& device, int minutes, std::int64_t end_ms) {
  constexpr int kPoints = 96;
  const bool inverter = device.rfind("inverter", 0) == 0;
  json::Writer out;
  out.begin_object().field("node_id", kNode).field("device", device).field("kind", inverter ? "inverter" : "battery").field("minutes", minutes).key("samples").begin_array();
  for (int i = 0; i < kPoints; ++i) {
    const double share = static_cast<double>(i) / (kPoints - 1);
    const double sun = std::sin(3.14159265358979 * share);
    const double ripple = std::sin(share * 37.0);
    out.begin_object().field("t", static_cast<long long>(end_ms - static_cast<std::int64_t>((1.0 - share) * minutes * 60000.0)));
    if (inverter) {
      out.key("pv_w").number(2500.0 * sun + 60.0 * ripple, 0).key("out_w").number(750.0 + 260.0 * ripple, 0).key("battery_v").number(49.5 + 3.0 * sun, 2).key("battery_a").number(30.0 * sun - 12.0, 1);
      out.key("battery_percent").number(40.0 + 45.0 * sun, 0).key("grid_v").number(230.0 + 2.0 * ripple, 1).field("mode", "line");
    } else {
      const double current = 26.0 * std::cos(6.283185307179586 * share);
      const double volts = 49.4 + 1.8 * sun + current * 0.01;
      out.field("modules", 4).key("soc_percent").number(40.0 + 45.0 * sun, 0).key("voltage_v").number(volts, 2).key("current_a").number(current, 1);
      out.key("temperature_max_c").number(23.0 + 3.0 * sun, 1).key("cell_min_v").number(volts / kCells - 0.012, 3).key("cell_max_v").number(volts / kCells + 0.009 + 0.003 * ripple, 3);
    }
    out.end_object();
  }
  out.end_array().end_object();
  return out.str();
}

// The text of the history of the cells of one battery (module) over the last `minutes`, ending now: the voltage of each cell as "cell1", "cell2" ... and the temperature of the battery.
inline std::string cell_history_answer(const std::string& device, int module, int minutes, std::int64_t end_ms) {
  constexpr int kPoints = 96;
  json::Writer out;
  out.begin_object().field("node_id", kNode).field("device", device).field("kind", "battery").field("minutes", minutes).field("module", module).key("samples").begin_array();
  for (int i = 0; i < kPoints; ++i) {
    const double share = static_cast<double>(i) / (kPoints - 1);
    const double sun = std::sin(3.14159265358979 * share);
    const double current = 26.0 * std::cos(6.283185307179586 * share);
    out.begin_object().field("t", static_cast<long long>(end_ms - static_cast<std::int64_t>((1.0 - share) * minutes * 60000.0)));
    out.key("voltage_v").number(49.4 + 1.8 * sun + current * 0.01, 2).key("current_a").number(current, 1).key("temperature_c").number(23.0 + 3.0 * sun, 1);
    for (int cell = 1; cell <= kCells; ++cell) {
      // every cell follows the charge and each keeps its own small offset, so that the charts of the cells are not all the same line
      const double offset = 0.004 * ((cell * 7 + module) % 5 - 2);
      out.key("cell" + std::to_string(cell)).number(3.300 + 0.06 * sun + current * 0.0004 + offset, 3);
    }
    out.end_object();
  }
  out.end_array().end_object();
  return out.str();
}

// The text of the energy the server would have counted for a view of the energy page (an hour, six hours or a day at a time), shaped as GET /api/v1/energy/history answers for the inverters:
// the panels follow the sun, the house takes a little all day and more in the evening, the batteries take the surplus and give back at night, and the grid is the rest. The grid of the
// first period is left unreported, as a node that was off would leave it.
inline std::string energy_answer(std::size_t range) {
  const EnergyRangeDef def = energy_ranges()[range < kEnergyRangeCount ? range : 0];
  const auto sun = [](int hour) { return hour >= 6 && hour <= 18 ? std::sin(3.14159265358979 * (hour - 6) / 12.0) : 0.0; };
  struct Period { double pv, load, charge, discharge, grid; };
  std::vector<Period> periods;
  Period total{0, 0, 0, 0, 0};
  for (int i = 0; i < def.buckets; ++i) {
    const double weather = def.bucket_hours == 24 ? 0.55 + 0.4 * std::sin(i * 1.3) : 1.0;
    double pv = 0, load = 0;
    for (int h = 0; h < def.bucket_hours; ++h) {
      const int hour = def.bucket_hours == 24 ? 12 : (i * def.bucket_hours + h) % 24;
      pv += def.bucket_hours == 24 ? 0.0 : 4200.0 * sun(hour) * weather;
      load += 350.0 + (hour >= 18 && hour <= 22 ? 380.0 : 0.0);
    }
    if (def.bucket_hours == 24) { pv = 27000.0 * weather; load = 11500.0 + 600.0 * std::sin(i * 0.7); }
    Period period;
    period.pv = pv;
    period.load = load;
    period.charge = 0.85 * std::max(0.0, pv - load) * 0.7;
    period.discharge = std::max(0.0, load - pv) * 0.6;
    period.grid = std::max(0.0, load - pv - period.discharge);
    total.pv += period.pv; total.load += period.load; total.charge += period.charge; total.discharge += period.discharge; total.grid += period.grid;
    periods.push_back(period);
  }
  json::Writer out;
  out.begin_object().field("kind", "inverter").field("subject", "total").field("step", def.step).field("coverage_pct", 100).field("partial", false);
  out.key("totals").begin_object().key("pv_wh").number(total.pv, 0).key("load_wh").number(total.load, 0).key("battery_charge_wh").number(total.charge, 0);
  out.key("battery_discharge_wh").number(total.discharge, 0).key("grid_import_est_wh").number(total.grid, 0).end_object();
  out.key("buckets").begin_array();
  for (std::size_t i = 0; i < periods.size(); ++i) {
    const Period& p = periods[i];
    out.begin_object().field("start", "2030-01-01T00:00:00.000Z").field("end", "2030-01-01T01:00:00.000Z").field("coverage_pct", i + 1 == periods.size() ? 60 : 100);
    out.field("sources", 1).field("sources_expected", 1).field("partial", i + 1 == periods.size());
    out.key("values").begin_object().key("pv_wh").number(p.pv, 0).key("load_wh").number(p.load, 0).key("battery_charge_wh").number(p.charge, 0).key("battery_discharge_wh").number(p.discharge, 0);
    out.key("grid_import_est_wh");
    if (i == 0) out.null();
    else out.number(p.grid, 0);
    out.end_object().end_object();
  }
  out.end_array();
  out.key("extras").begin_object().key("self_sufficiency_pct").number(total.load > 0 ? std::clamp(100.0 * (1.0 - total.grid / total.load), 0.0, 100.0) : 0.0, 0).end_object();
  out.end_object();
  return out.str();
}

// The installation of the energy accounting as the server would tell it (DEMO): two inverters (one heard by two paths), a battery group of two stacks, and one stack that belongs to
// nothing yet.
inline std::string topology_answer() {
  return R"json({"topology":{"inverters":[{"id":"i1","name":"DEMO A","paths":[{"source":"demo/inverter-1"},{"source":"demo-2/inverter-3"}]},{"id":"i2","name":"DEMO B","paths":[{"source":"demo/inverter-2"}]}],
"groups":[{"id":"g1","name":"DEMO US","members":[{"source":"demo/battery-1"},{"source":"demo/battery-2"}],"inverters":["i1","i2"]}]},"effective_from":"2030-06-01T10:00:00Z",
"sources":[{"kind":"inverter","source":"demo/inverter-1","name":"Inverter 1","owner":"i1"},{"kind":"inverter","source":"demo-2/inverter-3","name":"Inverter 3","owner":"i1"},
{"kind":"inverter","source":"demo/inverter-2","name":"Inverter 2","owner":"i2"},{"kind":"battery","source":"demo/battery-1","name":"US2000C","owner":"g1"},
{"kind":"battery","source":"demo/battery-2","name":"US3000C","owner":"g1"},{"kind":"battery","source":"demo/battery-3","name":"UP2500"}],
"warnings":[{"code":"unassigned","kind":"battery","source":"demo/battery-3"}]})json";
}

}  // namespace armor::solarhmi::demo
