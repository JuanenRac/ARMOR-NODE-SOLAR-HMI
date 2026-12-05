// ARMOR-NODE-SOLAR-HMI - the charts of the web access: the same history and the same plot (gaps, scale, levels, zoom) as the page of charts of the screen (core/chart_model.hpp). The browser only
// draws it. Which equipment is asked for is a number of the list the answer gives, so that no name travels in an address. No hardware.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <cstdio>
#include <string>
#include <string_view>

#include "chart_model.hpp"
#include "json.hpp"
#include "screen_text.hpp"
#include "server_link.hpp"
#include "solar_data.hpp"
#include "solar_view.hpp"

namespace armor::solarhmi::web {

constexpr std::int64_t kHistoryAgainMs = 30000;   // as often as the page of charts of the screen

struct HistoryQuery {
  bool inverter = false;
  std::size_t index = 0, chart = 0, range = 0;
  ZoomState zoom;
};

// The number after "name=" of the query; 0 when there is none or it is not a number of at most three digits.
inline std::size_t query_number(std::string_view uri, std::string_view name) {
  for (std::size_t at = uri.find_first_of("?&"); at != std::string_view::npos; at = uri.find('&', at + 1)) {
    const std::string_view rest = uri.substr(at + 1);
    if (rest.size() <= name.size() || rest.substr(0, name.size()) != name || rest[name.size()] != '=') continue;
    std::size_t value = 0, digits = 0;
    for (std::size_t i = name.size() + 1; i < rest.size() && rest[i] >= '0' && rest[i] <= '9' && digits < 4; ++i, ++digits) value = value * 10 + static_cast<std::size_t>(rest[i] - '0');
    return digits > 3 ? 0 : value;
  }
  return 0;
}

// "?kind=1&i=0&chart=2&range=1&zoom=0&pan=0": kind 1 is an inverter.
inline HistoryQuery history_query(std::string_view uri) {
  HistoryQuery q;
  q.inverter = query_number(uri, "kind") == 1;
  q.index = query_number(uri, "i");
  q.range = query_number(uri, "range");
  if (q.range >= kRangeMinutes.size()) q.range = 0;
  q.chart = query_number(uri, "chart");
  q.zoom = clamped(ZoomState{static_cast<int>(query_number(uri, "zoom")), static_cast<int>(query_number(uri, "pan"))});
  return q;
}

// The stack or inverter of the query in what the screen holds; false when there is none.
inline bool history_subject(const Snapshot& snapshot, const HistoryQuery& q, std::string& node, std::string& device) {
  if (q.inverter) {
    if (q.index >= snapshot.inverters.size()) return false;
    node = snapshot.inverters[q.index].node;
    device = snapshot.inverters[q.index].device;
    return true;
  }
  if (q.index >= snapshot.batteries.size()) return false;
  node = snapshot.batteries[q.index].node;
  device = snapshot.batteries[q.index].device;
  return true;
}

// The answer of the page. `reply` is what is held for the web; when it is of another equipment or range, or nothing came yet, only why is said.
inline std::string history_json(const Snapshot& snapshot, const HistoryQuery& q, const HistoryReply& reply, std::string_view language, const Thresholds& limits = Thresholds{}) {
  const std::string_view lang = text::effective_language(language);
  const auto word = [lang](std::string_view key) { return std::string(text::word(key, lang)); };
  json::Writer w;
  w.begin_object();
  w.key("subjects").begin_array();
  for (std::size_t i = 0; i < snapshot.batteries.size(); ++i)
    w.begin_object().field("kind", 0).field("i", static_cast<int>(i)).field("name", word("nav_batteries") + ": " + snapshot.batteries[i].node + " / " + snapshot.batteries[i].device).end_object();
  for (std::size_t i = 0; i < snapshot.inverters.size(); ++i)
    w.begin_object().field("kind", 1).field("i", static_cast<int>(i)).field("name", word("nav_inverters") + ": " + snapshot.inverters[i].node + " / " + snapshot.inverters[i].device).end_object();
  w.end_array();
  w.key("ranges").begin_array();
  for (const int minutes : kRangeMinutes) w.string(text::fill(word("range_hours"), std::to_string(minutes / 60)));
  w.end_array();
  std::string node, device;
  const bool found = history_subject(snapshot, q, node, device);
  const bool two = found && q.inverter && two_inputs(snapshot.inverters[q.index]);
  const std::size_t count = !q.inverter ? kChartCount : two ? kInverterChartCount : kInverterChartCount - 1;
  const std::size_t at = q.chart < count ? q.chart : 0;
  const auto chart_at = [&q](std::size_t i) -> const ChartDef& { return q.inverter ? inverter_chart_defs()[i] : chart_defs()[i]; };
  const ChartDef& def = chart_at(at);
  w.field("chart", static_cast<int>(at)).field("zoom", q.zoom.level).field("pan", q.zoom.pan).field("max_zoom", kMaxZoom).field("max_pan", max_pan(q.zoom.level));
  w.key("charts").begin_array();
  for (std::size_t i = 0; i < count; ++i) w.string(word(std::string_view(chart_at(i).word) == "soc" ? "chart_soc" : chart_at(i).word));
  w.end_array();
  w.field("last", word("last")).field("min", word("min")).field("max", word("max")).field("now", word("chart_now"));
  const int minutes = kRangeMinutes[q.range];
  const bool current = found && reply.history.node == node && reply.history.device == device && reply.history.minutes == minutes;
  const Plot plot = current ? make_plot(reply.history, def.id, minutes, q.zoom, limits) : Plot{};
  std::string note;
  if (!found) note = word("no_devices");
  else if (reply.failed) note = word(reply.result == LinkResult::kSignIn ? "history_sign_in" : reply.result == LinkResult::kNotAllowed ? "history_not_allowed" : "history_refused");
  else if (!current) note = word("history_loading");
  else if (!plot.any) note = word("history_empty");
  w.field("note", note).field("loading", found && !reply.failed && !current);
  w.key("plot").begin_object();
  if (plot.any) {
    w.field("unit", def.unit).field("low", format_axis(plot.scale.low, 3)).field("high", format_axis(plot.scale.high, 3)).field("step", format_axis(plot.scale.step, 3))
        .field("minutes", static_cast<int>(plot.window.span() / 60000));
    w.key("lines").begin_array();
    for (const LevelLine& line : plot.lines) w.begin_object().field("value", format_axis(line.value, 3)).field("bad", line.bad).end_object();
    w.end_array();
    w.key("series").begin_array();
    for (std::size_t s = 0; s < def.series_count; ++s) {
      char colour[8];
      std::snprintf(colour, sizeof colour, "#%06X", static_cast<unsigned>(def.series[s].colour & 0xFFFFFFu));
      const Stats& stats = plot.stats[s];
      w.begin_object().field("name", word(def.series[s].word)).field("colour", std::string(colour));
      w.field("last", stats.any ? format_axis(stats.last, def.decimals) : std::string("--")).field("min", stats.any ? format_axis(stats.min, def.decimals) : std::string("--"))
          .field("max", stats.any ? format_axis(stats.max, def.decimals) : std::string("--"));
      // one text for each point of the grid, "" where the line has a gap
      w.key("points").begin_array();
      for (const Reading& value : plot.bins[s]) w.string(value ? format_axis(*value, 3) : std::string());
      w.end_array().end_object();
    }
    w.end_array();
  }
  w.end_object().end_object();
  return w.str();
}

}  // namespace armor::solarhmi::web
