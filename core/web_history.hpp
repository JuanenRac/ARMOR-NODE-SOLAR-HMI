// ARMOR-NODE-SOLAR-HMI - the history of one battery stack or inverter for the web access: the same answer the screen draws its charts from (core/history_data.hpp), written as
// points of numbers, with null where a value is missing (a gap stays a gap in the browser too). It only writes; asking the server is the link's job.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <array>
#include <cstddef>
#include <string>
#include <string_view>

#include "history_data.hpp"
#include "json.hpp"

namespace armor::solarhmi::web {

// The names of the series, in the order of Metric: the keys the browser reads.
constexpr std::array<const char*, kMetricCount> kMetricNames = {"voltage", "current", "power", "soc", "temperature", "cell_max", "cell_min", "spread", "pv", "load", "grid", "pv1", "pv2"};

// The ranges the web page offers, in minutes (an hour, six hours, a day, a week, thirty days); anything else is refused.
constexpr std::array<int, 5> kHistoryRanges = {60, 360, 1440, 10080, 43200};

inline bool history_range_ok(int minutes) {
  for (const int range : kHistoryRanges) {
    if (range == minutes) return true;
  }
  return false;
}

// The value of `name` in the query of a request ("?a=1&b=2"), with %XX and + decoded; "" when missing, too long or holding a control character.
inline std::string query_value(std::string_view uri, std::string_view name) {
  const std::size_t question = uri.find('?');
  if (question == std::string_view::npos) return {};
  std::string_view query = uri.substr(question + 1);
  while (!query.empty()) {
    const std::size_t amp = query.find('&');
    const std::string_view pair = query.substr(0, amp);
    query = amp == std::string_view::npos ? std::string_view() : query.substr(amp + 1);
    const std::size_t equal = pair.find('=');
    if (equal == std::string_view::npos || pair.substr(0, equal) != name) continue;
    const std::string_view raw = pair.substr(equal + 1);
    std::string out;
    for (std::size_t i = 0; i < raw.size(); ++i) {
      char c = raw[i];
      if (c == '+') {
        c = ' ';
      } else if (c == '%') {
        if (i + 2 >= raw.size()) return {};   // a % without its two digits
        auto hex = [](char h) { return h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : h >= 'A' && h <= 'F' ? h - 'A' + 10 : -1; };
        const int high = hex(raw[i + 1]), low = hex(raw[i + 2]);
        if (high < 0 || low < 0) return {};
        c = static_cast<char>(high * 16 + low);
        i += 2;
      }
      if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f) return {};
      out.push_back(c);
      if (out.size() > 64) return {};
    }
    return out;
  }
  return {};
}

// The minutes of the query, or 0 when missing or not one of the ranges offered.
inline int history_minutes(std::string_view uri) {
  const std::string text = query_value(uri, "minutes");
  if (text.empty() || text.size() > 5) return 0;
  int minutes = 0;
  for (const char c : text) {
    if (c < '0' || c > '9') return 0;
    minutes = minutes * 10 + (c - '0');
  }
  return history_range_ok(minutes) ? minutes : 0;
}

// state: "ok" (the points are those of the history), "loading" (asked, not come yet: the browser asks again) or "failed" (the last ask could not be read).
inline std::string history_json(const History& history, std::string_view state) {
  json::Writer w;
  w.begin_object().field("state", state).field("node", history.node).field("device", history.device).field("minutes", history.minutes);
  w.key("metrics").begin_array();
  for (const char* name : kMetricNames) w.string(name);
  w.end_array();
  // a series that never has a value is left out of "present", so that the page offers only what can be drawn
  w.key("present").begin_array();
  for (std::size_t m = 0; m < kMetricCount; ++m) {
    for (const HistoryPoint& point : history.points) {
      if (point.v[m]) {
        w.string(kMetricNames[m]);
        break;
      }
    }
  }
  w.end_array();
  w.key("points").begin_array();
  for (const HistoryPoint& point : history.points) {
    w.begin_object().field("t", static_cast<long long>(point.t_ms));
    w.key("v").begin_array();
    for (const Reading& value : point.v) {
      if (value) w.number(*value);
      else w.null();
    }
    w.end_array().end_object();
  }
  w.end_array().end_object();
  return w.str();
}

}  // namespace armor::solarhmi::web
