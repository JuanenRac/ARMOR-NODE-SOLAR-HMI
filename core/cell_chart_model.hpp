// ARMOR-NODE-SOLAR-HMI - the arithmetic of the charts of the cells, apart from the drawing so that it is tried on a computer: one small chart for each cell of a battery, all on the same
// vertical scale (so that a cell that drifts away is seen against the others, as in ARMOR-STUDIO), each with its latest, lowest and highest voltage, and one more for the temperature of the
// battery (the server records no temperature for each cell). A cell whose latest voltage is outside the limits of the screen is a fault of that cell. Nothing here draws.
// A gap in the readings is a gap in the line: a value is only worked out between two real samples that are close in time, never beyond the first or the last one.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "cell_history.hpp"
#include "chart_model.hpp"
#include "solar_view.hpp"

namespace armor::solarhmi {

// One small chart: the grid of points handed to the drawing (empty where the line has a gap) and what it says of itself.
struct CellTile {
  bool temperature = false;              // the chart of the temperature of the battery, after those of the cells
  std::size_t cell = 0;                  // the cell, from 0 (not used by the temperature)
  std::vector<Reading> bins;             // kBins values
  Stats stats;                           // lowest, highest and latest value in the window
  bool fault = false;                    // the latest voltage of a cell is outside the limits
};

struct CellPlots {
  Window window;
  bool any = false;                      // at least one cell has a value in the window
  Scale volts;                           // one scale for every cell
  Scale temperature;                     // the scale of the temperature chart
  std::vector<LevelLine> lines;          // the limits of a cell worth drawing on every cell chart
  std::vector<CellTile> tiles;           // the cells in order, then the temperature when it has a value
};

namespace detail {

// The longest gap between two samples that still counts as one line: three times the usual spacing (the median), so a node that was off for a while leaves a gap.
inline std::int64_t longest_cell_join(const std::vector<std::int64_t>& times) {
  std::vector<std::int64_t> gaps;
  for (std::size_t i = 1; i < times.size(); ++i) gaps.push_back(times[i] - times[i - 1]);
  if (gaps.empty()) return 0;
  std::nth_element(gaps.begin(), gaps.begin() + static_cast<std::ptrdiff_t>(gaps.size() / 2), gaps.end());
  return std::max<std::int64_t>(gaps[gaps.size() / 2], 1) * 3;
}

// The value at the middle of each point of a grid of kBins, between the two real samples around it. `value(i)` is the value of the sample i, or NaN.
template <typename Value>
inline void fill_cell_bins(const std::vector<std::int64_t>& times, const Window& window, std::int64_t join, Value value, CellTile& tile) {
  tile.bins.assign(kBins, std::nullopt);
  Stats& stats = tile.stats;
  for (std::size_t i = 0; i < times.size(); ++i) {
    if (times[i] < window.from_ms || times[i] > window.to_ms) continue;
    const float v = value(i);
    if (!has_value(v)) continue;
    if (!stats.any) { stats.min = stats.max = v; stats.any = true; }
    stats.min = std::min(stats.min, static_cast<double>(v));
    stats.max = std::max(stats.max, static_cast<double>(v));
    stats.last = v;
  }
  std::size_t next = 0;   // the first sample at or after the centre of the point of the grid
  for (std::size_t bin = 0; bin < kBins; ++bin) {
    const double centre = static_cast<double>(window.from_ms) + (static_cast<double>(bin) + 0.5) * static_cast<double>(window.span()) / static_cast<double>(kBins);
    while (next < times.size() && static_cast<double>(times[next]) < centre) ++next;
    if (next == times.size()) break;   // beyond the newest sample: nothing is made up
    const float vb = value(next);
    if (!has_value(vb)) continue;
    if (static_cast<double>(times[next]) == centre) { tile.bins[bin] = static_cast<double>(vb); continue; }
    if (next == 0) continue;   // before the oldest sample
    const float va = value(next - 1);
    if (!has_value(va)) continue;
    if (times[next] - times[next - 1] > join) continue;   // a gap: the line is broken
    const double share = (centre - static_cast<double>(times[next - 1])) / static_cast<double>(times[next] - times[next - 1]);
    tile.bins[bin] = static_cast<double>(va) + (static_cast<double>(vb) - static_cast<double>(va)) * share;
  }
}

}  // namespace detail

// The charts of the cells of one battery for the last `minutes` ending at the newest sample.
inline CellPlots make_cell_plots(const CellHistory& history, int minutes, const Thresholds& limits) {
  CellPlots plots;
  plots.volts = nice_scale({});
  plots.temperature = nice_scale({});
  if (history.empty()) return plots;
  plots.window.to_ms = history.t_ms.back();
  plots.window.from_ms = plots.window.to_ms - static_cast<std::int64_t>(std::clamp(minutes, 1, kMaxHistoryMinutes)) * 60000;
  const std::int64_t join = detail::longest_cell_join(history.t_ms);
  std::vector<double> seen;
  for (std::size_t cell = 0; cell < history.cells; ++cell) {
    CellTile tile;
    tile.cell = cell;
    detail::fill_cell_bins(history.t_ms, plots.window, join, [&](std::size_t i) { return history.volt(i, cell); }, tile);
    if (tile.stats.any) {
      tile.fault = cell_level(tile.stats.last, limits) != Level::kOk;
      for (const Reading& value : tile.bins)
        if (value) seen.push_back(*value);
      plots.any = true;
    }
    plots.tiles.push_back(std::move(tile));
  }
  // the limits of a cell, drawn only when they are near the readings (the rule of the charts of a stack: a far one never flattens the curves)
  plots.lines = levels_in_view(seen, {{limits.cell_high_v, true}, {limits.cell_low_v, true}});
  std::vector<double> scaled = seen;
  for (const LevelLine& line : plots.lines) scaled.push_back(line.value);
  plots.volts = nice_scale(scaled);
  // the temperature of the battery, when the server said it at least once
  CellTile heat;
  heat.temperature = true;
  detail::fill_cell_bins(history.t_ms, plots.window, join, [&](std::size_t i) { return history.temperature_c[i]; }, heat);
  if (heat.stats.any) {
    std::vector<double> temperatures;
    for (const Reading& value : heat.bins)
      if (value) temperatures.push_back(*value);
    plots.temperature = nice_scale(temperatures);
    plots.tiles.push_back(std::move(heat));
  }
  return plots;
}

}  // namespace armor::solarhmi
