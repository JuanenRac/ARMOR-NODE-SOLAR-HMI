// ARMOR-NODE-SOLAR-HMI host tests - the arithmetic of the history charts: the seven charts and their colours (the same as Studio's), the nice scale, the levels in view, the touch zoom, the
// ticks of the time axis, the grid of points handed to the chart with its gaps, and what a finger on the chart reads.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <cmath>
#include <string>
#include <vector>

#include "chart_model.hpp"
#include "check.hpp"
#include "plant.hpp"

using namespace armor::solarhmi;

namespace {

bool same(double a, double b) { return std::fabs(a - b) < 1e-9; }

History made(sim::Scenario scenario, int minutes) {
  History out;
  if (read_history(sim::history_answer(scenario, minutes), out) != HistoryError::kNone) std::printf("the made-up history cannot be read\n");
  out.minutes = minutes;
  return out;
}

}  // namespace

int main() {
  const Thresholds limits;

  // ---- the seven charts, as the Batteries menu of Studio has them ----
  CHECK(kChartCount == 7 && chart_defs().size() == 7);
  const ChartId order[] = {ChartId::kVoltage, ChartId::kCurrent, ChartId::kPower, ChartId::kSoc, ChartId::kTemperature, ChartId::kCells, ChartId::kSpread};
  for (std::size_t i = 0; i < kChartCount; ++i) CHECK(chart_defs()[i].id == order[i] && chart_def(order[i]).series_count >= 1 && chart_def(order[i]).series_count <= 2);
  CHECK(chart_def(ChartId::kVoltage).series[0].colour == 0x00E5FF && std::string(chart_def(ChartId::kVoltage).unit) == "V");        // Studio: load colour
  CHECK(chart_def(ChartId::kCurrent).series[0].colour == 0xFFB020 && std::string(chart_def(ChartId::kCurrent).unit) == "A");        // pv
  CHECK(chart_def(ChartId::kPower).series[0].colour == 0x9B8CFF && std::string(chart_def(ChartId::kPower).unit) == "W");           // grid
  CHECK(chart_def(ChartId::kSoc).series[0].colour == 0x5DF0C4 && std::string(chart_def(ChartId::kSoc).unit) == "%");               // battery
  CHECK(chart_def(ChartId::kTemperature).series[0].colour == 0xFF7A85);                                                            // bad
  CHECK(chart_def(ChartId::kCells).series_count == 2 && chart_def(ChartId::kCells).series[0].metric == Metric::kCellMax && chart_def(ChartId::kCells).series[1].metric == Metric::kCellMin);
  CHECK(chart_def(ChartId::kCells).series[0].colour == 0xFFB020 && chart_def(ChartId::kCells).series[1].colour == 0x9B8CFF && chart_def(ChartId::kCells).decimals == 3);
  CHECK(chart_def(ChartId::kSpread).series[0].metric == Metric::kSpread && std::string(chart_def(ChartId::kSpread).unit) == "mV");
  CHECK(kRangeMinutes.size() == 5 && kRangeMinutes[0] == 60 && kRangeMinutes[1] == 360 && kRangeMinutes[2] == 1440 && kRangeMinutes[3] == 10080 && kRangeMinutes[4] == 43200);
  CHECK(kRangeMinutes[4] <= kMaxHistoryMinutes && !range_in_days(1440) && range_in_days(10080));   // seven days and a month, as Studio offers

  // ---- the levels each chart draws ----
  CHECK(level_lines(ChartId::kVoltage, limits).empty() && level_lines(ChartId::kCurrent, limits).empty() && level_lines(ChartId::kPower, limits).empty());
  CHECK(level_lines(ChartId::kSoc, limits).size() == 1 && same(level_lines(ChartId::kSoc, limits)[0].value, limits.soc_low_percent) && !level_lines(ChartId::kSoc, limits)[0].bad);
  CHECK(level_lines(ChartId::kTemperature, limits).size() == 2 && level_lines(ChartId::kTemperature, limits)[0].bad && !level_lines(ChartId::kTemperature, limits)[1].bad);
  CHECK(level_lines(ChartId::kCells, limits).size() == 2 && same(level_lines(ChartId::kCells, limits)[0].value, limits.cell_high_v) && same(level_lines(ChartId::kCells, limits)[1].value, limits.cell_low_v));
  CHECK(level_lines(ChartId::kSpread, limits).size() == 1 && same(level_lines(ChartId::kSpread, limits)[0].value, limits.spread_warn_mv));
  Thresholds changed;
  changed.soc_low_percent = 35;
  CHECK(same(level_lines(ChartId::kSoc, changed)[0].value, 35));   // the levels follow the settings of the screen
  changed.cell_high_v = 3.4;
  changed.cell_low_v = 3.1;
  CHECK(same(level_lines(ChartId::kCells, changed)[0].value, 3.4) && same(level_lines(ChartId::kCells, changed)[1].value, 3.1));   // the chart of the whole bank too

  // ---- the nice scale ----
  {
    const Scale empty = nice_scale({});
    CHECK(same(empty.low, 0) && same(empty.high, 1) && same(empty.step, 0.25));
    const Scale whole = nice_scale({0, 100});
    CHECK(same(whole.low, 0) && same(whole.high, 100) && same(whole.step, 20));
    const Scale volts = nice_scale({51.2, 52.8});
    CHECK(same(volts.low, 51.0) && same(volts.high, 53.0) && same(volts.step, 0.5));
    const Scale flat = nice_scale({5, 5});
    CHECK(flat.low <= 4 && flat.high >= 6 && flat.step > 0);
    CHECK(same(nice_scale({10, 100}).low, 0));    // a lowest value near zero reaches down to it
    CHECK(nice_scale({40, 100}).low > 0);
    const std::vector<std::vector<double>> sets = {{-30, 12}, {3.30, 3.52}, {0.001, 0.0035}, {-1500, 2400}, {23.4, 26.1}, {1e6, 5e6}, {-0.5, 0.5}};
    for (const std::vector<double>& values : sets) {
      double lo = values[0], hi = values[0];
      for (const double v : values) { lo = std::min(lo, v); hi = std::max(hi, v); }
      const Scale scale = nice_scale(values);
      CHECK(scale.low <= lo + 1e-12 && scale.high >= hi - 1e-12 && scale.step > 0);
      const double steps = (scale.high - scale.low) / scale.step;
      CHECK(steps >= 1 && steps <= 12);
    }
  }

  // ---- the levels in view (a far one never flattens the curves) ----
  {
    const std::vector<LevelLine> cells = level_lines(ChartId::kCells, limits);
    const std::vector<LevelLine> near_high = levels_in_view({3.30, 3.35}, cells);
    CHECK(near_high.size() == 1 && same(near_high[0].value, limits.cell_high_v));
    CHECK(levels_in_view({3.30, 3.35}, level_lines(ChartId::kTemperature, limits)).empty());   // 55 and 0 degrees are far from 3 volts
    CHECK(levels_in_view({}, cells).empty());
    CHECK(levels_in_view({3.0, 3.7}, cells).size() == 2);
  }

  // ---- numbers on the axes ----
  CHECK(format_axis(0.0, 2) == "0.00" && format_axis(-0.0, 2) == "0.00" && format_axis(3.5, 3) == "3.500" && format_axis(52.44, 1) == "52.4" && format_axis(-3.25, 2) == "-3.25");

  // ---- the stretch of time and the touch zoom ----
  const History hour = made(sim::Scenario::kNormal, 60);
  {
    const std::int64_t end = hour.points.back().t_ms;
    const Window whole = window_of(hour, 60, {});
    CHECK(whole.to_ms == end && whole.span() == 3600000);
    CHECK(window_of(hour, 60, ZoomState{1, 0}).span() == 1800000 && window_of(hour, 60, ZoomState{2, 0}).span() == 900000 && window_of(hour, 60, ZoomState{3, 0}).span() == 450000);
    const Window older = window_of(hour, 60, ZoomState{1, 1});
    CHECK(older.to_ms == end - 900000 && older.from_ms == end - 2700000);
    const Window oldest = window_of(hour, 60, ZoomState{1, 2});   // the other half of the range
    CHECK(oldest.to_ms == end - 1800000 && oldest.from_ms == end - 3600000);
    CHECK(window_of(hour, 60, ZoomState{1, 9}).from_ms == end - 3600000);   // a pan beyond the range stops at its start
    CHECK(window_of(hour, 60, ZoomState{9, 0}).span() == 450000);           // a zoom beyond the limit stops at the last level
  CHECK(window_of(hour, 0, {}).span() == 60000 && window_of(hour, 99999, {}).span() == 43200LL * 60000);   // the range itself is kept within 1 minute and thirty days
    CHECK(window_of(History{}, 60, {}).span() == 0);

    ZoomState zoom;
    CHECK(zoom_out(zoom).level == 0 && pan_newer(zoom).pan == 0 && pan_older(zoom).pan == 0);   // nothing to move when everything is shown
    zoom = zoom_in(zoom);
    CHECK(zoom.level == 1 && max_pan(1) == 2);
    zoom = pan_older(pan_older(pan_older(zoom)));
    CHECK(zoom.pan == 2);   // never beyond the oldest half
    zoom = zoom_in(zoom);
    CHECK(zoom.level == 2 && zoom.pan == 2 && max_pan(2) == 6);
    zoom = zoom_out(zoom);
    CHECK(zoom.level == 1 && zoom.pan == 1);
    zoom = zoom_in(zoom_in(zoom_in(zoom)));
    CHECK(zoom.level == kMaxZoom && zoom.pan <= max_pan(kMaxZoom));
    zoom = pan_newer(zoom_out(zoom_out(zoom_out(zoom))));
    CHECK(zoom.level == 0 && zoom.pan == 0);
  }

  // ---- how long before the newest reading ----
  CHECK(age_text(0, "now") == "now" && age_text(30000, "now") == "now" && age_text(31000, "now") == "-1 min");
  CHECK(age_text(30 * 60000, "now") == "-30 min" && age_text(89 * 60000, "now") == "-89 min");
  CHECK(age_text(90 * 60000, "now") == "-1.5 h" && age_text(360 * 60000, "now") == "-6 h" && age_text(1440 * 60000LL, "now") == "-24 h");
  CHECK(age_text(40 * 3600000LL, "now") == "-2 d" && age_text(0, "jetzt") == "jetzt");

  // ---- the grid of points ----
  {
    const Plot plot = make_plot(hour, ChartId::kVoltage, 60, {}, limits);
    CHECK(plot.any && plot.id == ChartId::kVoltage && plot.bins[0].size() == kBins && plot.bins[1].empty());
    CHECK(plot.samples_in_window == hour.points.size());
    std::size_t filled = 0;
    for (const Reading& value : plot.bins[0]) filled += value ? 1 : 0;
    CHECK(filled == kBins);   // a line with no gap is a line with a value at every point
    CHECK(plot.stats[0].any && same(plot.stats[0].last, *value_of(hour.points.back(), Metric::kVoltage)));
    CHECK(plot.stats[0].min <= plot.stats[0].last && plot.stats[0].last <= plot.stats[0].max);
    CHECK(plot.scale.low <= plot.stats[0].min && plot.scale.high >= plot.stats[0].max && plot.lines.empty());
    for (const Reading& value : plot.bins[0]) CHECK(value && *value >= plot.stats[0].min - 1e-9 && *value <= plot.stats[0].max + 1e-9);   // between real samples, never beyond them
  }
  {
    // half the window: fewer samples, still a whole line
    const Plot zoomed = make_plot(hour, ChartId::kCurrent, 60, ZoomState{1, 0}, limits);
    CHECK(zoomed.any && zoomed.samples_in_window > 40 && zoomed.samples_in_window < hour.points.size());
    std::size_t filled = 0;
    for (const Reading& value : zoomed.bins[0]) filled += value ? 1 : 0;
    CHECK(filled == kBins);
  }
  {
    // two series and the levels of the cells that are near enough to count
    const Plot cells = make_plot(hour, ChartId::kCells, 60, {}, limits);
    CHECK(cells.bins[0].size() == kBins && cells.bins[1].size() == kBins && cells.stats[0].any && cells.stats[1].any);
    CHECK(cells.lines.size() == 1 && cells.lines[0].bad && same(cells.lines[0].value, limits.cell_high_v));
    CHECK(cells.scale.high >= limits.cell_high_v);                                 // a level in view reaches into the scale
    for (std::size_t i = 0; i < kBins; ++i) CHECK(*cells.bins[0][i] >= *cells.bins[1][i]);
  }
  {
    const Plot soc = make_plot(hour, ChartId::kSoc, 60, {}, limits);
    CHECK(soc.lines.size() == 1 && same(soc.scale.low, 0));          // the level of the low charge, and a scale that reaches down to it
    const Plot spread = make_plot(hour, ChartId::kSpread, 60, {}, limits);
    CHECK(spread.stats[0].any && spread.stats[0].min >= 0 && spread.lines.empty());   // 100 mV is far from a spread of about 20
    const Plot power = make_plot(hour, ChartId::kPower, 60, {}, limits);
    CHECK(power.stats[0].min < 0 && power.stats[0].max > 0 && power.scale.low < 0 && power.scale.high > 0);   // the battery gives and takes
  }
  {
    // a node that was off leaves a gap in the middle of the line, and the two ends are whole
    const History gap = made(sim::Scenario::kNodeSilent, 360);
    const Plot plot = make_plot(gap, ChartId::kVoltage, 360, {}, limits);
    std::size_t empty = 0;
    for (const Reading& value : plot.bins[0]) empty += value ? 0 : 1;
    CHECK(empty >= 10 && empty < kBins / 2);
    CHECK(plot.bins[0].front() && plot.bins[0].back());
    CHECK(!plot.bins[0][kBins / 2]);
    // and the gap is one stretch, not many
    int runs = 0;
    for (std::size_t i = 1; i < kBins; ++i) runs += (!plot.bins[0][i] && plot.bins[0][i - 1]) ? 1 : 0;
    CHECK(runs == 1);
  }
  {
    // one sample: it is the last value, and nothing is made up around it
    History one;
    CHECK(read_history(R"({"node_id":"n","device":"d","minutes":60,"samples":[{"t":5000000,"voltage_v":52.1,"soc_percent":70}]})", one) == HistoryError::kNone);
    const Plot plot = make_plot(one, ChartId::kVoltage, 60, {}, limits);
    CHECK(plot.any && same(plot.stats[0].last, 52.1));
    for (const Reading& value : plot.bins[0]) CHECK(!value);
    // a series with no readings at all draws nothing
    const Plot temperature = make_plot(one, ChartId::kTemperature, 60, {}, limits);
    CHECK(!temperature.any && !temperature.stats[0].any && same(temperature.scale.high, 1));
  }
  {
    // an empty history
    const Plot plot = make_plot(History{}, ChartId::kVoltage, 60, {}, limits);
    CHECK(!plot.any && plot.window.span() == 0 && same(plot.scale.low, 0) && same(plot.scale.high, 1));
  }
  {
    // a stretch of the past that holds no sample at all
    const Plot older = make_plot(hour, ChartId::kVoltage, 60, ZoomState{3, max_pan(3)}, limits);
    CHECK(older.window.to_ms < hour.points.back().t_ms);
  }

  // ---- what a finger on the chart reads ----
  {
    const Plot plot = make_plot(hour, ChartId::kVoltage, 60, {}, limits);
    const Cursor first = cursor_at(plot, 0.0), middle = cursor_at(plot, 0.5), last = cursor_at(plot, 1.0);
    CHECK(first.bin == 0 && middle.bin == kBins / 2 && last.bin == kBins - 1);
    CHECK(first.age_ms > middle.age_ms && middle.age_ms > last.age_ms && last.age_ms >= 0 && last.age_ms < 3600000 / static_cast<std::int64_t>(kBins));
    CHECK(first.value[0] && same(*first.value[0], *plot.bins[0][0]) && !first.value[1]);
    CHECK(cursor_at(plot, -3.0).bin == 0 && cursor_at(plot, 9.0).bin == kBins - 1);
    // in a gap the finger reads nothing
    const History gap = made(sim::Scenario::kNodeSilent, 360);
    const Plot hole = make_plot(gap, ChartId::kCurrent, 360, {}, limits);
    CHECK(!cursor_at(hole, 0.5).value[0]);
    // two series are read together
    const Plot cells = make_plot(hour, ChartId::kCells, 60, {}, limits);
    CHECK(cursor_at(cells, 0.3).value[0] && cursor_at(cells, 0.3).value[1]);
  }

  FINISH("test_chart_model");
}
