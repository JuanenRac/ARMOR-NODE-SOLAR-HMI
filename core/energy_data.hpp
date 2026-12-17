// ARMOR-NODE-SOLAR-HMI - what the screen reads of the energy the server has counted: the answer of GET /api/v1/energy/history for the inverters of the installation (what the panels gave,
// what the house took, what went into and came out of the batteries and what was bought from the grid, per hour, per six hours or per day), as the energy page of ARMOR-STUDIO reads it,
// and the arithmetic of the bar charts of that page. Nothing here draws.
// A figure the server says is `null` (nobody reported it) is not there: it is never a zero and never a bar. The grid import is the server's ESTIMATE (the inverters do not measure the
// grid), and the page says so.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "chart_model.hpp"
#include "json.hpp"
#include "solar_data.hpp"

namespace armor::solarhmi {

// The figures of an inverter's hour the page shows, with the names the server gives them.
enum class EnergyField : std::size_t { kPv = 0, kLoad, kCharge, kDischarge, kGridImport };
constexpr std::size_t kEnergyFieldCount = 5;
inline const std::array<const char*, kEnergyFieldCount>& energy_field_names() {
  static const std::array<const char*, kEnergyFieldCount> names = {"pv_wh", "load_wh", "battery_charge_wh", "battery_discharge_wh", "grid_import_est_wh"};
  return names;
}

// The three views of the page: the last day by hours, the last week by six hours and the last month by days. The server answers the span of the step when it is not told one (a day for
// 1h, a week for 6h and thirty days for 24h), so the screen does not need the date.
struct EnergyRangeDef {
  const char* step;     // the `step` of the route
  int bucket_hours;     // how long a period is
  int buckets;          // how many periods the span has
};
constexpr std::size_t kEnergyRangeCount = 3;
inline const std::array<EnergyRangeDef, kEnergyRangeCount>& energy_ranges() {
  static const std::array<EnergyRangeDef, kEnergyRangeCount> ranges = {{{"1h", 1, 24}, {"6h", 6, 28}, {"24h", 24, 30}}};
  return ranges;
}
// How long the span of a view is, in minutes (the names of its button come from it).
inline int energy_range_minutes(std::size_t range) {
  const EnergyRangeDef& def = energy_ranges()[range < kEnergyRangeCount ? range : 0];
  return def.bucket_hours * def.buckets * 60;
}

// The most periods one answer may hold: a guard, the server gives one more than the span at most.
constexpr std::size_t kMaxEnergyBuckets = 64;

struct EnergyBucket {
  std::array<Reading, kEnergyFieldCount> wh;   // indexed by EnergyField; nothing where the server said null
  int coverage_pct = 0;                        // how much of the period the readings cover
  bool partial = false;
};

struct EnergyHistory {
  int range = -1;                              // the index in energy_ranges() that was asked (-1: nothing was read)
  std::vector<EnergyBucket> buckets;           // oldest first
  std::array<Reading, kEnergyFieldCount> totals;
  Reading self_sufficiency_pct;                // the share of the house's energy that did not come from the grid, as the server works it out
  int coverage_pct = 0;
  std::string step;                            // as the server says it
  std::size_t skipped = 0;                     // periods that could not be read or were beyond the limit
  bool empty() const { return buckets.empty(); }
};

enum class EnergyError { kNone, kTooBig, kNotJson, kShape };

namespace detail {

inline int percent_of(const json::Value& object, std::string_view name) {
  const json::Value* member = object.get(name);
  if (member == nullptr || !member->is_number() || !std::isfinite(member->number)) return 0;
  return static_cast<int>(std::lround(std::clamp(member->number, 0.0, 100.0)));
}

inline void read_fields(const json::Value& object, std::array<Reading, kEnergyFieldCount>& out) {
  for (std::size_t i = 0; i < kEnergyFieldCount; ++i) out[i] = number_in(object, energy_field_names()[i], 0, 1e9);
}

}  // namespace detail

// Reads one answer for the inverters. On any error `out` is left empty: half an answer is never shown. A period that is not an object, or has no values, is skipped; beyond the limit the
// oldest go first.
inline EnergyError read_energy(std::string_view text, EnergyHistory& out) {
  out = EnergyHistory{};
  if (text.size() > json::kMaxText) return EnergyError::kTooBig;
  json::Value document;
  if (!json::parse(text, document)) return EnergyError::kNotJson;
  const json::Value* buckets = document.get("buckets");
  if (!document.is_object() || buckets == nullptr || !buckets->is_array()) return EnergyError::kShape;
  if (document.string_or("kind", "") != "inverter") return EnergyError::kShape;
  out.step = document.string_or("step", "");
  for (const json::Value& bucket : buckets->items) {
    const json::Value* values = bucket.is_object() ? bucket.get("values") : nullptr;
    if (values == nullptr || !values->is_object()) { ++out.skipped; continue; }
    EnergyBucket one;
    detail::read_fields(*values, one.wh);
    one.coverage_pct = detail::percent_of(bucket, "coverage_pct");
    one.partial = bucket.bool_or("partial", false);
    out.buckets.push_back(std::move(one));
  }
  if (out.buckets.size() > kMaxEnergyBuckets) {
    out.skipped += out.buckets.size() - kMaxEnergyBuckets;
    out.buckets.erase(out.buckets.begin(), out.buckets.end() - static_cast<std::ptrdiff_t>(kMaxEnergyBuckets));
  }
  const json::Value* totals = document.get("totals");
  if (totals != nullptr && totals->is_object()) detail::read_fields(*totals, out.totals);
  const json::Value* extras = document.get("extras");
  if (extras != nullptr && extras->is_object()) out.self_sufficiency_pct = detail::number_in(*extras, "self_sufficiency_pct", 0, 100);
  out.coverage_pct = detail::percent_of(document, "coverage_pct");
  return EnergyError::kNone;
}

// ---- the charts ----

// A tab of the page: one figure as a row of bars, with the word of its name and its colour. The grid import is the one the server estimates.
struct EnergyTab {
  const char* word;
  std::uint32_t colour;
  EnergyField field;
  bool estimated;
};
constexpr std::size_t kEnergyTabCount = 5;
inline const std::array<EnergyTab, kEnergyTabCount>& energy_tabs() {
  static const std::array<EnergyTab, kEnergyTabCount> tabs = {{{"solar_power", kColourPv, EnergyField::kPv, false},
                                                               {"load_power", kColourLoad, EnergyField::kLoad, false},
                                                               {"energy_in", 0x2F9E83, EnergyField::kCharge, false},
                                                               {"energy_out", kColourBattery, EnergyField::kDischarge, false},
                                                               {"grid", kColourGrid, EnergyField::kGridImport, true}}};
  return tabs;
}

struct EnergyPlot {
  bool any = false;                 // at least one period has a value
  Scale scale;                      // in kWh, from zero
  std::vector<Reading> kwh;         // one for every period of the history, empty where nobody reported
  Reading total_kwh;                // what the server says for the whole span
};

// The bars of one tab. The values are in kWh and the scale starts at zero (a bar is a quantity, so its base is never moved).
inline EnergyPlot make_energy_plot(const EnergyHistory& history, std::size_t tab) {
  EnergyPlot plot;
  const auto at = static_cast<std::size_t>(energy_tabs()[tab < kEnergyTabCount ? tab : 0].field);
  std::vector<double> seen = {0.0};
  for (const EnergyBucket& bucket : history.buckets) {
    if (bucket.wh[at]) {
      plot.kwh.push_back(*bucket.wh[at] / 1000.0);
      seen.push_back(*bucket.wh[at] / 1000.0);
      plot.any = true;
    } else {
      plot.kwh.push_back(std::nullopt);
    }
  }
  if (history.totals[at]) plot.total_kwh = *history.totals[at] / 1000.0;
  plot.scale = nice_scale(seen);
  return plot;
}

// "412 Wh", "3.42 kWh", "112.4 kWh"; "--" for what nobody reported.
inline std::string format_energy(const Reading& wh) {
  if (!wh) return "--";
  char text[32];
  if (*wh < 1000.0) std::snprintf(text, sizeof text, "%.0f Wh", *wh);
  else if (*wh < 100000.0) std::snprintf(text, sizeof text, "%.2f kWh", *wh / 1000.0);
  else std::snprintf(text, sizeof text, "%.1f kWh", *wh / 1000.0);
  return text;
}

}  // namespace armor::solarhmi
