// ARMOR-NODE-SOLAR-HMI - what the screen reads of the history of one battery stack (or of an inverter: its panels, load, grid and the battery side): the answer of GET /api/v1/panel/solar/history (a few points, evenly spread, the newest always among
// them), with the two figures Studio derives from it: the power (voltage times current) and the spread of the cells (highest minus lowest, in millivolts).
// A value that is missing, of another type or out of the range of the contract is simply not there: it is never drawn as a zero, and a point is never moved to make a line look whole.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "json.hpp"
#include "solar_data.hpp"

namespace armor::solarhmi {

// The series a chart can draw, in the order of the table below. The names are the keys of the server's samples (the same as Studio's).
enum class Metric : std::size_t { kVoltage = 0, kCurrent, kPower, kSoc, kTemperature, kCellMax, kCellMin, kSpread, kPv, kLoad, kGrid, kPv1, kPv2 };   // the last five are an inverter's; kPv1 and kPv2 only when it has two panel inputs
constexpr std::size_t kMetricCount = 13;

// The most points one answer may hold: the server cuts a history to 96 points for a day and 192 beyond, so this is a guard and not a limit that is ever reached.
constexpr std::size_t kMaxHistoryPoints = 200;
// The most minutes the server gives to a wall screen (thirty days, averaged over equal steps).
constexpr int kMaxHistoryMinutes = 43200;

struct HistoryPoint {
  std::int64_t t_ms = 0;                 // when the server took the sample, milliseconds since 1970
  std::array<Reading, kMetricCount> v;   // indexed by Metric
};

struct History {
  std::string node, device;
  int minutes = 0;                       // what was asked
  std::vector<HistoryPoint> points;      // oldest first
  std::size_t skipped = 0;               // samples that could not be read, were out of order or beyond the limit
  bool empty() const { return points.empty(); }
};

enum class HistoryError { kNone, kTooBig, kNotJson, kShape };

inline const Reading& value_of(const HistoryPoint& point, Metric metric) { return point.v[static_cast<std::size_t>(metric)]; }

// Reads one answer. On any error `out` is left empty: half an answer is never shown. A point whose time is missing or goes back in time is skipped, and so is one beyond the limit
// (the oldest go first: what matters is the end of the line).
inline HistoryError read_history(std::string_view text, History& out) {
  out = History{};
  if (text.size() > json::kMaxText) return HistoryError::kTooBig;
  json::Value document;
  if (!json::parse(text, document)) return HistoryError::kNotJson;
  const json::Value* samples = document.get("samples");
  if (!document.is_object() || samples == nullptr || !samples->is_array()) return HistoryError::kShape;
  out.node = document.string_or("node_id", "");
  out.device = document.string_or("device", "");
  out.minutes = static_cast<int>(document.integer_or("minutes", 0, 0, 43200));
  std::int64_t last_t = -1;
  const bool inverter = document.string_or("kind", "") == "inverter";
  for (const json::Value& sample : samples->items) {
    if (!sample.is_object()) { ++out.skipped; continue; }
    const json::Value* time = sample.get("t");
    if (time == nullptr || !time->is_number() || !std::isfinite(time->number) || time->number < 0 || time->number > 4e12) { ++out.skipped; continue; }
    const auto t_ms = static_cast<std::int64_t>(time->number);
    if (t_ms < last_t) { ++out.skipped; continue; }
    HistoryPoint point;
    point.t_ms = t_ms;
    if (inverter) {
      point.v[static_cast<std::size_t>(Metric::kVoltage)] = detail::number_in(sample, "battery_v", 0, 1000);
      point.v[static_cast<std::size_t>(Metric::kCurrent)] = detail::number_in(sample, "battery_a", -1000, 1000);
      point.v[static_cast<std::size_t>(Metric::kSoc)] = detail::number_in(sample, "battery_percent", 0, 100);
      point.v[static_cast<std::size_t>(Metric::kPv)] = detail::number_in(sample, "pv_w", 0, 100000);
      // a second panel input: pv_w stays the sum, the first input is what is left of it
      const Reading second = detail::number_in(sample, "pv2_w", 0, 100000);
      const Reading total = point.v[static_cast<std::size_t>(Metric::kPv)];
      if (second && total) {
        point.v[static_cast<std::size_t>(Metric::kPv1)] = *total > *second ? *total - *second : 0.0;
        point.v[static_cast<std::size_t>(Metric::kPv2)] = *second;
      }
      point.v[static_cast<std::size_t>(Metric::kLoad)] = detail::number_in(sample, "out_w", 0, 100000);
      point.v[static_cast<std::size_t>(Metric::kGrid)] = detail::number_in(sample, "grid_v", 0, 600);
      out.points.push_back(std::move(point));
      last_t = t_ms;
      continue;
    }
    point.v[static_cast<std::size_t>(Metric::kVoltage)] = detail::number_in(sample, "voltage_v", 0, 1000);
    point.v[static_cast<std::size_t>(Metric::kCurrent)] = detail::number_in(sample, "current_a", -1000, 1000);
    point.v[static_cast<std::size_t>(Metric::kSoc)] = detail::number_in(sample, "soc_percent", 0, 100);
    point.v[static_cast<std::size_t>(Metric::kTemperature)] = detail::number_in(sample, "temperature_max_c", -50, 200);
    point.v[static_cast<std::size_t>(Metric::kCellMax)] = detail::number_in(sample, "cell_max_v", 0, 10);
    point.v[static_cast<std::size_t>(Metric::kCellMin)] = detail::number_in(sample, "cell_min_v", 0, 10);
    const Reading& volts = point.v[static_cast<std::size_t>(Metric::kVoltage)];
    const Reading& amps = point.v[static_cast<std::size_t>(Metric::kCurrent)];
    if (volts && amps) point.v[static_cast<std::size_t>(Metric::kPower)] = *volts * *amps;
    const Reading& high = point.v[static_cast<std::size_t>(Metric::kCellMax)];
    const Reading& low = point.v[static_cast<std::size_t>(Metric::kCellMin)];
    if (high && low && *high >= *low) point.v[static_cast<std::size_t>(Metric::kSpread)] = std::round((*high - *low) * 1000.0);
    out.points.push_back(std::move(point));
    last_t = t_ms;
  }
  if (out.points.size() > kMaxHistoryPoints) {
    out.skipped += out.points.size() - kMaxHistoryPoints;
    out.points.erase(out.points.begin(), out.points.end() - static_cast<std::ptrdiff_t>(kMaxHistoryPoints));
  }
  return HistoryError::kNone;
}

}  // namespace armor::solarhmi
