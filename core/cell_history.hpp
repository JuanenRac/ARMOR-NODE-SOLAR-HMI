// ARMOR-NODE-SOLAR-HMI - what the screen reads of the history of ONE battery (a module of a stack) and of its cells: the answer of GET /api/v1/panel/solar/history with `module`, where
// every sample carries the voltage of each cell as "cell1", "cell2" ... and the temperature of the battery. The server records no temperature for each cell, so a chart of a cell is
// always a chart of its voltage; the temperature is the one of the whole battery.
// The values are kept as 32-bit numbers in two flat lists (one value for every cell of every sample, NaN where the server did not say it), so that the biggest answer (32 cells over the
// most points the server gives) takes about 25 kB, which the firmware keeps in the external RAM (an allocation of that size never goes to the internal one).
// A value that is missing, of another type or out of the range of the contract is simply not there: it is never drawn as a zero.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#include "json.hpp"
#include "solar_data.hpp"

namespace armor::solarhmi {

// The most cells of one battery the server records is kMaxCells (core/solar_data.hpp); the most points one answer may hold is a guard: the server gives at most 192.
constexpr std::size_t kMaxCellPoints = 200;
// The highest number of a battery in a stack, as the route takes it.
constexpr int kMaxModuleNumber = 32;

enum class CellHistoryError { kNone, kTooBig, kNotJson, kShape };

struct CellHistory {
  std::string node, device;
  int module = 0;                          // the battery of the stack this is the history of (1 to 32), as the server says it
  int minutes = 0;                         // what was asked
  std::size_t cells = 0;                   // how many cells: the highest number any sample names
  std::vector<std::int64_t> t_ms;          // when the server took each sample, milliseconds since 1970, oldest first
  std::vector<float> volts;                // t_ms.size() * cells values, one sample after another; NaN where the cell was not said
  std::vector<float> temperature_c;        // one for every sample; NaN where it was not said
  std::size_t skipped = 0;                 // samples that could not be read, were out of order or beyond the limit
  bool empty() const { return t_ms.empty(); }
  std::size_t points() const { return t_ms.size(); }
  float volt(std::size_t point, std::size_t cell) const { return volts[point * cells + cell]; }
};

inline bool has_value(float value) { return !std::isnan(value); }

namespace detail {

// One value of a sample inside a range, or NaN.
inline float cell_number(const json::Value& sample, std::string_view name, double lowest, double highest) {
  const json::Value* member = sample.get(name);
  if (member == nullptr || !member->is_number() || !std::isfinite(member->number) || member->number < lowest || member->number > highest) return std::numeric_limits<float>::quiet_NaN();
  return static_cast<float>(member->number);
}

}  // namespace detail

// Reads one answer. On any error `out` is left empty: half an answer is never shown. A sample whose time is missing or goes back in time is skipped, and so is one beyond the limit
// (the oldest go first: what matters is the end of the line).
inline CellHistoryError read_cell_history(std::string_view text, CellHistory& out) {
  out = CellHistory{};
  if (text.size() > json::kMaxText) return CellHistoryError::kTooBig;
  json::Value document;
  if (!json::parse(text, document)) return CellHistoryError::kNotJson;
  const json::Value* samples = document.get("samples");
  if (!document.is_object() || samples == nullptr || !samples->is_array()) return CellHistoryError::kShape;
  out.node = document.string_or("node_id", "");
  out.device = document.string_or("device", "");
  out.module = static_cast<int>(document.integer_or("module", 0, 0, kMaxModuleNumber));
  out.minutes = static_cast<int>(document.integer_or("minutes", 0, 0, 43200));
  // the samples that can be read, and how many cells the most complete of them has
  std::vector<const json::Value*> usable;
  std::int64_t last_t = -1;
  std::size_t most_cells = 0;
  for (const json::Value& sample : samples->items) {
    if (!sample.is_object()) { ++out.skipped; continue; }
    const json::Value* time = sample.get("t");
    if (time == nullptr || !time->is_number() || !std::isfinite(time->number) || time->number < 0 || time->number > 4e12) { ++out.skipped; continue; }
    const auto t_ms = static_cast<std::int64_t>(time->number);
    if (t_ms < last_t) { ++out.skipped; continue; }
    last_t = t_ms;
    usable.push_back(&sample);
    for (std::size_t cell = kMaxCells; cell > most_cells; --cell)
      if (sample.get("cell" + std::to_string(cell)) != nullptr) { most_cells = cell; break; }
  }
  if (usable.size() > kMaxCellPoints) {
    out.skipped += usable.size() - kMaxCellPoints;
    usable.erase(usable.begin(), usable.end() - static_cast<std::ptrdiff_t>(kMaxCellPoints));
  }
  out.cells = most_cells;
  out.t_ms.reserve(usable.size());
  out.volts.reserve(usable.size() * most_cells);
  out.temperature_c.reserve(usable.size());
  for (const json::Value* sample : usable) {
    out.t_ms.push_back(static_cast<std::int64_t>(sample->get("t")->number));
    out.temperature_c.push_back(detail::cell_number(*sample, "temperature_c", -50, 200));
    for (std::size_t cell = 1; cell <= most_cells; ++cell) out.volts.push_back(detail::cell_number(*sample, "cell" + std::to_string(cell), 0, 10));
  }
  return CellHistoryError::kNone;
}

}  // namespace armor::solarhmi
