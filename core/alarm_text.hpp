// ARMOR-NODE-SOLAR-HMI - an alarm told in full: what it is on (equipment, battery, cell), the value and the limit it passed, which node sends it and for how long the
// screen has been seeing it. Nothing here draws.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "release_check.hpp"
#include "screen_model.hpp"
#include "screen_text.hpp"

namespace armor::solarhmi {

// "node/device" split in its two halves.
inline std::string node_of(const AlarmItem& item) { return item.device.substr(0, item.device.find('/')); }
inline std::string unit_of(const AlarmItem& item) {
  const std::size_t slash = item.device.find('/');
  return slash == std::string::npos ? std::string() : item.device.substr(slash + 1);
}

// "bank1 · Battery 3 · Cell 7"
inline std::string alarm_where(const AlarmItem& item, std::string_view language) {
  std::string out = unit_of(item);
  if (item.module > 0) out += " \xC2\xB7 " + std::string(text::word("module", language)) + " " + std::to_string(item.module);
  if (item.cell > 0) out += " \xC2\xB7 " + std::string(text::word("cell_one", language)) + " " + std::to_string(item.cell);
  return out;
}

// "Cell voltage too high: 3.612 V (limit 3.550 V)"
inline std::string alarm_what(const AlarmItem& item, std::string_view language) {
  std::string out(text::word(item.key, language));
  if (!item.detail.empty()) out += ": " + item.detail;
  if (!item.limit.empty()) out += " (" + text::fill(text::word("alarm_limit", language), item.limit) + ")";
  return out;
}

// "Node solar-1 · for 12 min"; without the time when it is not known (age_s < 0).
inline std::string alarm_from(const AlarmItem& item, long age_s, std::string_view language) {
  std::string out = text::fill(text::word("alarm_node", language), node_of(item));
  if (age_s >= 0) out += " \xC2\xB7 " + text::fill(text::word("alarm_since", language), release_check::age_text(age_s));
  return out;
}

// The same alarm: the same kind, on the same equipment, battery and cell (what the alarm clock tells apart).
inline bool same_alarm(const AlarmItem& a, const AlarmItem& b) {
  return std::string_view(a.key) == std::string_view(b.key) && a.device == b.device && a.module == b.module && a.cell == b.cell;
}

// One line of the detail of an alarm: the word of its name and what it says. A line that has nothing to say is not listed.
struct AlarmRow {
  const char* label;   // a word of the table of the screen
  std::string value;
};

// The detail of an alarm, line by line: how serious it is, the node, the equipment, the battery, the cell, what is wrong, the value, the limit and for how long it has been seen.
inline std::vector<AlarmRow> alarm_rows(const AlarmItem& item, long age_s, std::string_view language) {
  std::vector<AlarmRow> rows;
  rows.push_back({"alarm_level", std::string(text::word(mark_of(item.level).word, language))});
  rows.push_back({"alarm_node_name", node_of(item)});
  rows.push_back({"alarm_equipment", unit_of(item).empty() ? std::string("--") : unit_of(item)});
  if (item.module > 0) rows.push_back({"module", std::to_string(item.module)});
  if (item.cell > 0) rows.push_back({"cell_one", std::to_string(item.cell)});
  rows.push_back({"alarm_what", std::string(text::word(item.key, language))});
  if (!item.detail.empty()) rows.push_back({"alarm_value", item.detail});
  if (!item.limit.empty()) rows.push_back({"alarm_limit_name", item.limit});
  rows.push_back({"alarm_seen_for", age_s >= 0 ? release_check::age_text(age_s) : std::string("--")});
  return rows;
}

// Since when each alarm has been seen. An alarm that stays away for less than the forget time (a minute unless the settings say otherwise) keeps its time: a reading that was missed is not a new alarm.
class AlarmClock {
 public:
  static constexpr std::uint32_t kForgetMs = 60000;

  void see(const std::vector<AlarmItem>& alarms, std::uint32_t now_ms, std::uint32_t forget_ms = kForgetMs) {
    for (const AlarmItem& item : alarms) {
      auto [at, added] = seen_.try_emplace(key_of(item), Times{now_ms, now_ms});
      if (!added) at->second.last = now_ms;
    }
    for (auto at = seen_.begin(); at != seen_.end();) at = now_ms - at->second.last > forget_ms ? seen_.erase(at) : std::next(at);
  }

  long age_s(const AlarmItem& item, std::uint32_t now_ms) const {
    const auto at = seen_.find(key_of(item));
    return at == seen_.end() ? -1 : static_cast<long>((now_ms - at->second.first) / 1000u);
  }

 private:
  struct Times {
    std::uint32_t first = 0, last = 0;
  };
  using Key = std::tuple<std::string, std::string, int, int>;
  static Key key_of(const AlarmItem& item) { return {item.key, item.device, item.module, item.cell}; }
  std::map<Key, Times> seen_;
};

}  // namespace armor::solarhmi
