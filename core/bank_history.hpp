// ARMOR-NODE-SOLAR-HMI - the history of the whole battery bank, from the histories of its stacks, by the same rule as ARMOR-STUDIO (mergeBank and bankBucketMs of src/solarTotals.ts):
// a step is given only when every stack that has a history said something in it (a sum with a stack missing would look like a drop); currents and powers add up (only when every stack
// tells them), the voltage and the charge are the mean, the temperature and the cells are the extremes and the spread is worked out from those.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

#include "history_data.hpp"

namespace armor::solarhmi {

// The name the screen asks the link for the bank with: the node is empty.
constexpr const char* kBankDevice = "bank";
constexpr std::size_t kMaxBankStacks = 16;

inline std::int64_t bank_bucket_ms(int minutes) {
  const auto steps = static_cast<std::int64_t>(std::ceil(static_cast<double>(minutes) * 60000.0 / 600.0));
  return std::max<std::int64_t>(60000, steps);
}

inline History merge_bank(const std::vector<History>& histories, int minutes) {
  History out;
  out.device = kBankDevice;
  out.minutes = minutes;
  std::vector<const History*> used;
  for (const History& one : histories)
    if (!one.points.empty()) used.push_back(&one);
  if (used.empty()) return out;
  const std::int64_t bucket = bank_bucket_ms(minutes);
  std::map<std::int64_t, std::vector<const HistoryPoint*>> steps;
  for (std::size_t stack = 0; stack < used.size(); ++stack)
    for (const HistoryPoint& point : used[stack]->points) {
      std::vector<const HistoryPoint*>& row = steps[point.t_ms / bucket * bucket];
      if (row.empty()) row.assign(used.size(), nullptr);
      row[stack] = &point;   // the last of the step
    }
  for (const auto& step : steps) {
    if (std::find(step.second.begin(), step.second.end(), nullptr) != step.second.end()) continue;
    HistoryPoint merged;
    merged.t_ms = step.first;
    enum class How { kTotal, kMean, kMost, kLeast };
    const auto put = [&](Metric metric, How how, bool every_stack) {
      double total = 0, most = 0, least = 0;
      std::size_t count = 0;
      for (const HistoryPoint* point : step.second) {
        const Reading& value = value_of(*point, metric);
        if (!value) continue;
        total += *value;
        most = count == 0 ? *value : std::max(most, *value);
        least = count == 0 ? *value : std::min(least, *value);
        ++count;
      }
      if (count == 0 || (every_stack && count != used.size())) return;
      merged.v[static_cast<std::size_t>(metric)] = how == How::kTotal ? total : how == How::kMean ? total / static_cast<double>(count) : how == How::kMost ? most : least;
    };
    put(Metric::kCurrent, How::kTotal, true);
    put(Metric::kPower, How::kTotal, true);
    put(Metric::kVoltage, How::kMean, false);
    put(Metric::kSoc, How::kMean, false);
    put(Metric::kTemperature, How::kMost, false);
    put(Metric::kCellMin, How::kLeast, false);
    put(Metric::kCellMax, How::kMost, false);
    const Reading& high = value_of(merged, Metric::kCellMax);
    const Reading& low = value_of(merged, Metric::kCellMin);
    if (high && low) merged.v[static_cast<std::size_t>(Metric::kSpread)] = std::round((*high - *low) * 1000.0);
    out.points.push_back(std::move(merged));
  }
  if (out.points.size() > kMaxHistoryPoints) out.points.erase(out.points.begin(), out.points.end() - static_cast<std::ptrdiff_t>(kMaxHistoryPoints));
  return out;
}

}  // namespace armor::solarhmi
