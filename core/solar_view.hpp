// ARMOR-NODE-SOLAR-HMI - the decisions behind what is drawn: when the data is old, how worried a cell, a module or a battery looks, and how a mark blinks.
// Nothing here draws. An alarm is never said with colour or blinking alone: every level has an icon and a word.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "solar_data.hpp"

namespace armor::solarhmi {

// ---- the link to the server ----
struct LinkPolicy {
  // How long after the last complete turn the data counts as old. A turn is one request for the list and one for each battery, so with many batteries it takes a while
  // even over a kept connection: 15 seconds flagged a healthy screen as "old" and read only.
  std::int64_t stale_after_ms = 30000;
};

enum class Link { kNever, kOnline, kStale };

inline Link link_of(std::optional<std::int64_t> last_answer_ms, std::int64_t now_ms, const LinkPolicy& policy = {}) {
  if (!last_answer_ms.has_value()) return Link::kNever;
  const std::int64_t age = now_ms - *last_answer_ms;
  return age >= 0 && age < policy.stale_after_ms ? Link::kOnline : Link::kStale;
}

// Without a fresh answer the screen only reads: what it shows is marked as old and no order is offered.
inline bool read_only(Link link) { return link != Link::kOnline; }

// ---- thresholds (settings of the screen; the starting values are the ones of the server's energy alarms where it has one) ----
struct Thresholds {
  double cell_high_v = 3.55;      // lithium iron phosphate
  double cell_low_v = 2.90;
  int spread_warn_mv = 100;
  double temp_high_c = 55;
  double temp_low_c = 0;
  double soc_low_percent = 20;
};

struct CellStats {
  double min_v = 0, max_v = 0;
  int delta_mv = 0;
  std::size_t min_index = 0, max_index = 0;
};

inline bool is_unread(const std::vector<int>& unread, std::size_t index) { return std::find(unread.begin(), unread.end(), static_cast<int>(index)) != unread.end(); }

// The lowest and highest of the cells that are read: a cell the electronics do not read is not the lowest of the pack.
inline std::optional<CellStats> cell_stats(const std::vector<double>& cells, const std::vector<int>& unread = {}) {
  CellStats stats;
  bool any = false;
  for (std::size_t i = 0; i < cells.size(); ++i) {
    if (is_unread(unread, i)) continue;
    if (!any || cells[i] < stats.min_v) { stats.min_v = cells[i]; stats.min_index = i; }
    if (!any || cells[i] > stats.max_v) { stats.max_v = cells[i]; stats.max_index = i; }
    any = true;
  }
  if (!any) return std::nullopt;
  stats.delta_mv = static_cast<int>(std::lround((stats.max_v - stats.min_v) * 1000.0));
  return stats;
}

// A notice, a protection or alarm, and a fault of the battery's electronics (worst): the fault is red and still, only an alarm blinks.
enum class Level { kOk = 0, kWarn = 1, kAlarm = 2, kFault = 3 };

// The level of a battery's own word, as Studio and the phone read it: High, Low and the like are notices, a word never seen is taken as a protection.
inline Level state_level(const BatteryState& state) {
  if (state.word == "SysError") return Level::kFault;
  const bool notice = state.word == "High" || state.word == "Low" || state.word == "COCAlm" || state.word == "DOCAlm";
  return notice && state.column != "system" ? Level::kWarn : Level::kAlarm;
}

inline Level worst(Level a, Level b) { return static_cast<int>(a) >= static_cast<int>(b) ? a : b; }

inline Level cell_level(double volts, const Thresholds& limits) {
  return volts >= limits.cell_high_v || volts <= limits.cell_low_v ? Level::kAlarm : Level::kOk;
}

// The hottest and the coldest figure of the cells of a module: the overall temperature (an average on some batteries), the module's own lowest and highest, and the sensors that sit on cells.
// Sensors of the electronics, the MOSFETs and the room are not cells.
struct ModuleTemperatures {
  std::optional<double> coldest, hottest;
};
inline ModuleTemperatures cell_temperatures(const Module& module) {
  ModuleTemperatures out;
  const auto take = [&out](const Reading& c) {
    if (!c) return;
    if (!out.coldest || *c < *out.coldest) out.coldest = *c;
    if (!out.hottest || *c > *out.hottest) out.hottest = *c;
  };
  take(module.temperature_c);
  take(module.temperature_low_c);
  take(module.temperature_high_c);
  for (const TemperatureSensor& s : module.sensors)
    if (s.kind == "cells" || s.kind == "probe") take(Reading(s.c));
  return out;
}
// The figure that breaks a limit (the hot one first); empty when none does.
inline std::optional<double> temperature_out(const Module& module, const Thresholds& limits) {
  const ModuleTemperatures t = cell_temperatures(module);
  if (t.hottest && *t.hottest >= limits.temp_high_c) return t.hottest;
  if (t.coldest && *t.coldest <= limits.temp_low_c) return t.coldest;
  return std::nullopt;
}

inline Level module_level(const Module& module, const Thresholds& limits) {
  if (!module.present) return Level::kWarn;
  Level level = module.cells_unread.empty() ? Level::kOk : Level::kFault;
  for (std::size_t i = 0; i < module.cells_v.size(); ++i)
    if (!is_unread(module.cells_unread, i)) level = worst(level, cell_level(module.cells_v[i], limits));
  for (const BatteryState& state : module.states) level = worst(level, state_level(state));
  if (!module.left_out.empty()) level = worst(level, Level::kWarn);
  if (temperature_out(module, limits)) level = worst(level, Level::kAlarm);
  const std::optional<CellStats> stats = cell_stats(module.cells_v, module.cells_unread);
  if (stats && stats->delta_mv >= limits.spread_warn_mv) level = worst(level, Level::kWarn);
  if (module.soc_percent && *module.soc_percent <= limits.soc_low_percent) level = worst(level, Level::kWarn);
  return level;
}

inline Level battery_level(const Battery& battery, const Thresholds& limits) {
  Level level = battery.alarm || battery.protecting ? Level::kAlarm : Level::kOk;
  for (const Module& module : battery.stack) level = worst(level, module_level(module, limits));
  if (battery.soc_percent && *battery.soc_percent <= limits.soc_low_percent) level = worst(level, Level::kWarn);
  if (battery.stale) level = worst(level, Level::kWarn);
  return level;
}

// ---- how long the bank lasts, and where its extreme cells are ----
// The estimate of ARMOR-STUDIO (timeLeft in solarTotals.ts): the hours to full while charging, or to empty while discharging, at the current of now. Below this current,
// either way, the bank counts as resting and no time is said; nor with old data or a missing figure.
constexpr double kTimeLeftMinA = 0.5;

struct TimeLeft {
  bool to_full = false;
  double hours = 0;
};

inline std::optional<TimeLeft> time_left(const Battery& battery) {
  if (battery.stale || !battery.capacity_ah || !battery.current_a || std::fabs(*battery.current_a) < kTimeLeftMinA) return std::nullopt;
  const double now = *battery.capacity_ah, current = *battery.current_a;
  if (current < 0) return now > 0 ? std::optional<TimeLeft>(TimeLeft{false, now / -current}) : std::nullopt;
  if (!battery.full_capacity_ah || *battery.full_capacity_ah <= now) return std::nullopt;
  return TimeLeft{true, (*battery.full_capacity_ah - now) / current};
}

// "3 h 20 min", "45 min" or "> 99 h", as Studio writes it.
inline std::string hours_text(double hours) {
  if (hours > 99) return "> 99 h";
  const long minutes = std::lround(hours * 60), whole = minutes / 60;
  if (whole == 0) return std::to_string(minutes) + " min";
  return std::to_string(whole) + " h " + std::to_string(minutes % 60) + " min";
}

// The lowest and the highest cell of a whole bank: the module it is in (its number) and the cell (from 0).
struct CellPlace {
  int module = 0;
  std::size_t cell = 0;
  double volts = 0;
};
struct BankEnds {
  CellPlace lowest, highest;
};

inline std::optional<BankEnds> bank_ends(const Battery& battery) {
  std::optional<BankEnds> ends;
  for (const Module& module : battery.stack) {
    const std::optional<CellStats> stats = cell_stats(module.cells_v, module.cells_unread);
    if (!stats) continue;
    const CellPlace low{module.n, stats->min_index, stats->min_v}, high{module.n, stats->max_index, stats->max_v};
    if (!ends) ends = BankEnds{low, high};
    if (low.volts < ends->lowest.volts) ends->lowest = low;
    if (high.volts > ends->highest.volts) ends->highest = high;
  }
  return ends;
}

// ---- the sockets of the bank ----
// A socket is a stack the server lists; it is live while its answer is not old. Studio says "3" when all answer and "2 / 3" when one is old (BatteryBank.tsx).
struct SocketCount {
  int sockets = 0, live = 0;
};

inline SocketCount socket_count(const std::vector<Battery>& batteries) {
  SocketCount count;
  count.sockets = static_cast<int>(batteries.size());
  for (const Battery& battery : batteries)
    if (!battery.stale) ++count.live;
  return count;
}

inline std::string sockets_text(const SocketCount& count) {
  return count.live == count.sockets ? std::to_string(count.sockets) : std::to_string(count.live) + " / " + std::to_string(count.sockets);
}

// ---- marks and blinking ----
struct Mark {
  const char* icon;   // name of a symbol of the screen
  const char* word;   // key of the word in the eight languages
};

inline Mark mark_of(Level level) {
  switch (level) {
    case Level::kFault: return {"fault", "level_fault"};
    case Level::kAlarm: return {"alert", "level_alarm"};
    case Level::kWarn: return {"warning", "level_warning"};
    default: return {"check", "level_ok"};
  }
}

constexpr std::int64_t kMinBlinkHalfPeriodMs = 250;   // never more than two blinks a second

// Whether a mark is lit now. Only an alarm blinks; the others stay lit.
inline bool lit(Level level, std::int64_t now_ms, std::int64_t half_period_ms = 500) {
  if (level != Level::kAlarm) return true;
  const std::int64_t half = half_period_ms < kMinBlinkHalfPeriodMs ? kMinBlinkHalfPeriodMs : half_period_ms;
  return (now_ms / half) % 2 == 0;
}

}  // namespace armor::solarhmi
