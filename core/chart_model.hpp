// ARMOR-NODE-SOLAR-HMI - the arithmetic of the history charts, apart from the drawing so that it is tried on a computer: which charts there are (the same seven, with the same series and
// colours, as the Batteries menu of ARMOR-STUDIO), the time ranges, the nice scale of the vertical axis, the levels worth drawing, the window of a touch zoom, and the values on a fixed
// grid of points that the drawing hands to the chart. Nothing here draws.
// A gap in the readings is a gap in the line: a value is only worked out between two real samples that are close in time, never beyond the first or the last one.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "history_data.hpp"
#include "solar_view.hpp"

namespace armor::solarhmi {

// ---- the charts and their series (the names, colours and units of ARMOR-STUDIO's BatteryCharts) ----
enum class ChartId : std::size_t { kVoltage = 0, kCurrent, kPower, kSoc, kTemperature, kCells, kSpread, kInvPower, kInvVoltage, kInvCurrent, kInvSoc, kInvGrid, kInvPanels };
constexpr std::size_t kChartCount = 7;           // the charts of a battery
constexpr std::size_t kInverterChartCount = 6;   // and those of an inverter, after them; the last one only for an inverter with two panel inputs

// The colours of Studio's solar menus (SOLAR_COLOURS), as the screen draws them.
constexpr std::uint32_t kColourPv = 0xFFB020, kColourLoad = 0x00E5FF, kColourBattery = 0x5DF0C4, kColourGrid = 0x9B8CFF, kColourBad = 0xFF7A85;

struct SeriesDef {
  Metric metric = Metric::kVoltage;
  const char* word = "";          // key of the word in the table of the screen
  std::uint32_t colour = 0;
};

struct ChartDef {
  ChartId id = ChartId::kVoltage;
  const char* word = "";          // key of the title
  const char* unit = "";
  int decimals = 0;
  std::size_t series_count = 1;
  std::array<SeriesDef, 2> series{};
};

inline const std::array<ChartDef, kChartCount>& chart_defs() {
  static const std::array<ChartDef, kChartCount> defs = {{
      {ChartId::kVoltage, "voltage", "V", 2, 1, {{{Metric::kVoltage, "voltage", kColourLoad}, {}}}},
      {ChartId::kCurrent, "current", "A", 1, 1, {{{Metric::kCurrent, "current", kColourPv}, {}}}},
      {ChartId::kPower, "chart_power", "W", 0, 1, {{{Metric::kPower, "chart_power", kColourGrid}, {}}}},
      {ChartId::kSoc, "soc", "%", 0, 1, {{{Metric::kSoc, "soc", kColourBattery}, {}}}},
      {ChartId::kTemperature, "temperature", "\xC2\xB0" "C", 1, 1, {{{Metric::kTemperature, "temperature", kColourBad}, {}}}},
      {ChartId::kCells, "cells", "V", 3, 2, {{{Metric::kCellMax, "max", kColourPv}, {Metric::kCellMin, "min", kColourGrid}}}},
      {ChartId::kSpread, "spread", "mV", 0, 1, {{{Metric::kSpread, "spread", kColourPv}, {}}}},
  }};
  return defs;
}

// The charts of an inverter: the panels against the load, the battery side as the inverter reads it, and the grid.
inline const std::array<ChartDef, kInverterChartCount>& inverter_chart_defs() {
  static const std::array<ChartDef, kInverterChartCount> defs = {{
      {ChartId::kInvPower, "chart_power", "W", 0, 2, {{{Metric::kPv, "solar_power", kColourPv}, {Metric::kLoad, "load_power", kColourLoad}}}},
      {ChartId::kInvVoltage, "voltage", "V", 2, 1, {{{Metric::kVoltage, "voltage", kColourLoad}, {}}}},
      {ChartId::kInvCurrent, "current", "A", 1, 1, {{{Metric::kCurrent, "current", kColourPv}, {}}}},
      {ChartId::kInvSoc, "soc", "%", 0, 1, {{{Metric::kSoc, "soc", kColourBattery}, {}}}},
      {ChartId::kInvGrid, "grid", "V", 0, 1, {{{Metric::kGrid, "grid", kColourGrid}, {}}}},
      {ChartId::kInvPanels, "chart_panels", "W", 0, 2, {{{Metric::kPv1, "pv1", kColourPv}, {Metric::kPv2, "pv2", kColourBattery}}}},
  }};
  return defs;
}

inline const ChartDef& chart_def(ChartId id) {
  const auto at = static_cast<std::size_t>(id);
  return at < kChartCount ? chart_defs()[at] : inverter_chart_defs()[(at - kChartCount) % kInverterChartCount];
}

// The ranges a wall screen can ask for: 1 hour, 6 hours, a day, seven days and thirty days, as Studio and the phones offer. The long ones come averaged by the server (it keeps a
// month of five-minute means); the screen keeps none of it.
constexpr std::array<int, 5> kRangeMinutes = {60, 360, 1440, 10080, 43200};
// The text of a range button: hours up to a day, days beyond.
inline bool range_in_days(int minutes) { return minutes > 1440; }

// A cell of lithium iron phosphate below or above these is a fault, as Studio judges it (it draws these two lines on the chart of the cells).
constexpr double kCellLowV = 2.8, kCellHighV = 3.65;

// A level worth drawing as a dashed line: red when crossing it is a fault, amber when it is a warning.
struct LevelLine {
  double value = 0;
  bool bad = false;
};

// The levels of a chart, from the thresholds of the screen (which start as the server's energy alarm levels).
inline std::vector<LevelLine> level_lines(ChartId id, const Thresholds& limits) {
  switch (id) {
    case ChartId::kSoc: return {{limits.soc_low_percent, false}};
    case ChartId::kTemperature: return {{limits.temp_high_c, true}, {limits.temp_low_c, false}};
    case ChartId::kCells: return {{kCellHighV, true}, {kCellLowV, true}};
    case ChartId::kSpread: return {{static_cast<double>(limits.spread_warn_mv), false}};
    default: return {};
  }
}

// ---- the vertical axis ----
struct Scale {
  double low = 0, high = 1, step = 0.25;
};

// The scale of Studio's charts: round numbers, about `ticks` steps, down to zero when the lowest value is near it.
inline Scale nice_scale(const std::vector<double>& values, int ticks = 4) {
  if (values.empty()) return {};
  double low = values.front(), high = values.front();
  for (const double value : values) {
    low = std::min(low, value);
    high = std::max(high, value);
  }
  if (low == high) {
    low -= 1;
    high += 1;
  }
  if (low > 0 && low < (high - low) * 0.5) low = 0;
  const double raw = (high - low) / static_cast<double>(std::max(1, ticks));
  const double magnitude = std::pow(10.0, std::floor(std::log10(raw)));
  const double norm = raw / magnitude;
  const double step = (norm < 1.5 ? 1.0 : norm < 3 ? 2.0 : norm < 7 ? 5.0 : 10.0) * magnitude;
  return {std::floor(low / step) * step, std::ceil(high / step) * step, step};
}

// The levels no further from the data than the data is wide, so that a far one never flattens the curves (Studio's rule).
inline std::vector<LevelLine> levels_in_view(const std::vector<double>& values, const std::vector<LevelLine>& lines) {
  if (values.empty()) return {};
  double low = values.front(), high = values.front();
  for (const double value : values) {
    low = std::min(low, value);
    high = std::max(high, value);
  }
  const double reach = std::max({high - low, std::fabs(high) * 0.1, 0.1});
  std::vector<LevelLine> out;
  for (const LevelLine& line : lines)
    if (line.value >= low - reach && line.value <= high + reach) out.push_back(line);
  return out;
}

inline std::string format_axis(double value, int decimals) {
  char text[32];
  std::snprintf(text, sizeof text, "%.*f", decimals, value == 0 ? 0.0 : value);   // never "-0"
  return text;
}

// ---- the horizontal axis and the touch zoom ----
struct Window {
  std::int64_t from_ms = 0, to_ms = 0;
  std::int64_t span() const { return to_ms - from_ms; }
};

// Zoom level 0 shows the whole range; each level halves the stretch shown. `pan` moves it towards the past in half-windows (0: the newest end).
struct ZoomState {
  int level = 0;
  int pan = 0;
};
constexpr int kMaxZoom = 3;

inline int max_pan(int level) { return level <= 0 ? 0 : 2 * ((1 << level) - 1); }

inline ZoomState clamped(ZoomState zoom) {
  zoom.level = std::clamp(zoom.level, 0, kMaxZoom);
  zoom.pan = std::clamp(zoom.pan, 0, max_pan(zoom.level));
  return zoom;
}
inline ZoomState zoom_in(ZoomState zoom) { ++zoom.level; return clamped(zoom); }
// Zooming out keeps the middle of the stretch where it was, as near as the grid of half-windows allows.
inline ZoomState zoom_out(ZoomState zoom) {
  if (zoom.level <= 0) return zoom;
  --zoom.level;
  zoom.pan /= 2;
  return clamped(zoom);
}
inline ZoomState pan_older(ZoomState zoom) { ++zoom.pan; return clamped(zoom); }
inline ZoomState pan_newer(ZoomState zoom) { --zoom.pan; return clamped(zoom); }

// The stretch of time shown: the range asked for, ending at the newest sample, cut by the zoom.
inline Window window_of(const History& history, int minutes, ZoomState zoom) {
  Window window;
  if (history.points.empty()) return window;
  zoom = clamped(zoom);
  const std::int64_t end = history.points.back().t_ms;
  const std::int64_t full = static_cast<std::int64_t>(std::clamp(minutes, 1, kMaxHistoryMinutes)) * 60000;
  const std::int64_t span = full >> zoom.level;
  window.to_ms = end - (span / 2) * zoom.pan;
  window.from_ms = window.to_ms - span;
  return window;
}

// "now", "-30 min", "-6 h", "-2 d": how long before the end of the window a mark is. `now_word` is the word of the language.
inline std::string age_text(std::int64_t age_ms, const std::string& now_word) {
  if (age_ms <= 30000) return now_word;
  const double minutes = static_cast<double>(age_ms) / 60000.0;
  char text[32];
  if (minutes < 90) std::snprintf(text, sizeof text, "-%d min", static_cast<int>(std::lround(minutes)));
  else if (minutes < 36 * 60) {
    const double hours = minutes / 60.0;
    if (std::fabs(hours - std::round(hours)) < 0.05) std::snprintf(text, sizeof text, "-%d h", static_cast<int>(std::lround(hours)));
    else std::snprintf(text, sizeof text, "-%.1f h", hours);
  } else std::snprintf(text, sizeof text, "-%d d", static_cast<int>(std::lround(minutes / 1440.0)));
  return text;
}

// ---- the plot ----
constexpr std::size_t kBins = 96;   // the grid of points handed to the chart; the server gives at most as many samples

struct Stats {
  bool any = false;
  double min = 0, max = 0, last = 0;
};

struct Plot {
  ChartId id = ChartId::kVoltage;
  Window window;
  Scale scale;
  bool any = false;                                   // at least one value in the window
  std::size_t samples_in_window = 0;
  std::array<std::vector<Reading>, 2> bins;           // kBins values per series, empty where the line has a gap
  std::array<Stats, 2> stats;
  std::vector<LevelLine> lines;                       // the levels worth drawing in this window
};

namespace detail {

// The longest gap between two samples that still counts as one line: three times the usual spacing (the median), so a node that was off for a while leaves a gap.
inline std::int64_t longest_join(const History& history) {
  std::vector<std::int64_t> gaps;
  for (std::size_t i = 1; i < history.points.size(); ++i) gaps.push_back(history.points[i].t_ms - history.points[i - 1].t_ms);
  if (gaps.empty()) return 0;
  std::nth_element(gaps.begin(), gaps.begin() + static_cast<std::ptrdiff_t>(gaps.size() / 2), gaps.end());
  return std::max<std::int64_t>(gaps[gaps.size() / 2], 1) * 3;
}

}  // namespace detail

inline Plot make_plot(const History& history, ChartId id, int minutes, ZoomState zoom, const Thresholds& limits) {
  Plot plot;
  plot.id = id;
  const ChartDef& def = chart_def(id);
  plot.window = window_of(history, minutes, zoom);
  for (std::size_t s = 0; s < def.series_count; ++s) plot.bins[s].assign(kBins, std::nullopt);
  if (history.points.empty() || plot.window.span() <= 0) {
    plot.scale = nice_scale({});
    return plot;
  }
  const std::int64_t join = detail::longest_join(history);
  std::vector<double> seen;
  for (std::size_t s = 0; s < def.series_count; ++s) {
    const Metric metric = def.series[s].metric;
    Stats& stats = plot.stats[s];
    for (const HistoryPoint& point : history.points) {
      if (point.t_ms < plot.window.from_ms || point.t_ms > plot.window.to_ms) continue;
      const Reading& value = value_of(point, metric);
      if (!value) continue;
      if (!stats.any) { stats.min = stats.max = *value; stats.any = true; }
      stats.min = std::min(stats.min, *value);
      stats.max = std::max(stats.max, *value);
      stats.last = *value;
      seen.push_back(*value);
      if (s == 0) ++plot.samples_in_window;
    }
    // the value at the middle of each point of the grid, between the two real samples around it
    std::size_t next = 0;   // the first sample at or after the centre of the point of the grid
    for (std::size_t bin = 0; bin < kBins; ++bin) {
      const double centre = static_cast<double>(plot.window.from_ms) + (static_cast<double>(bin) + 0.5) * static_cast<double>(plot.window.span()) / static_cast<double>(kBins);
      while (next < history.points.size() && static_cast<double>(history.points[next].t_ms) < centre) ++next;
      if (next == history.points.size()) break;   // beyond the newest sample: nothing is made up
      const HistoryPoint& b = history.points[next];
      const Reading& vb = value_of(b, metric);
      if (!vb) continue;
      if (static_cast<double>(b.t_ms) == centre) { plot.bins[s][bin] = *vb; continue; }
      if (next == 0) continue;   // before the oldest sample
      const HistoryPoint& a = history.points[next - 1];
      const Reading& va = value_of(a, metric);
      if (!va) continue;
      if (b.t_ms - a.t_ms > join) continue;   // a gap: the line is broken
      const double share = (centre - static_cast<double>(a.t_ms)) / static_cast<double>(b.t_ms - a.t_ms);
      plot.bins[s][bin] = *va + (*vb - *va) * share;
    }
  }
  plot.any = !seen.empty();
  plot.lines = levels_in_view(seen, level_lines(id, limits));
  std::vector<double> scaled = seen;
  for (const LevelLine& line : plot.lines) scaled.push_back(line.value);
  plot.scale = nice_scale(scaled);
  return plot;
}

// What a finger on the chart reads: the point of the grid under it, how long before the end of the window it is, and the value of each series there.
struct Cursor {
  std::size_t bin = 0;
  std::int64_t age_ms = 0;
  std::array<Reading, 2> value;
};

inline Cursor cursor_at(const Plot& plot, double fraction) {
  Cursor cursor;
  const double clamped_fraction = std::clamp(fraction, 0.0, 1.0);
  cursor.bin = std::min(kBins - 1, static_cast<std::size_t>(clamped_fraction * static_cast<double>(kBins)));
  const double centre = (static_cast<double>(cursor.bin) + 0.5) * static_cast<double>(plot.window.span()) / static_cast<double>(kBins);
  cursor.age_ms = static_cast<std::int64_t>(static_cast<double>(plot.window.span()) - centre);
  for (std::size_t s = 0; s < 2; ++s)
    if (!plot.bins[s].empty()) cursor.value[s] = plot.bins[s][cursor.bin];
  return cursor;
}

}  // namespace armor::solarhmi
