// ARMOR-NODE-SOLAR-HMI - the settings of the screen that have known values: what the drop-down list of each one offers. The values are the same texts the serial console takes, so a
// choice is applied like a typed one and nothing changes in what is stored. A value set by hand (console, web) that is not in the list is offered as it is and stays selected.
// Names, passwords and addresses are not here: they are typed.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "screen_text.hpp"
#include "time_zones.hpp"

namespace armor::solarhmi::choices {

struct Choice {
  std::string value;     // what is applied
  std::string text;      // what the list says, when `word` is empty
  std::string word;      // a key of core/screen_text.hpp, or ""
};

struct List {
  std::vector<Choice> items;   // empty: the setting has no list (it is typed, or it is a switch)
  std::size_t selected = 0;    // the item of the current value
  bool manual = false;         // after the items the screen offers "other...", which opens the keyboard

  explicit operator bool() const { return !items.empty(); }
};

namespace detail {

inline void add(List& list, std::string_view value, std::string_view text = {}, std::string_view word = {}) {
  list.items.push_back({std::string(value), std::string(text.empty() ? value : text), std::string(word)});
}

}  // namespace detail

// The list of the setting `key` with `current` selected; an empty list for a setting that has none.
inline List of(std::string_view key, std::string_view current) {
  List list;
  using detail::add;
  if (key == "server.port") {
    for (const char* port : {"18080", "80", "443", "8443"}) add(list, port);
    list.manual = true;
  } else if (key == "screen.off") {
    add(list, "0", {}, "choice_never");
    add(list, "30", "30 s");
    add(list, "60", "1 min");
    add(list, "120", "2 min");
    add(list, "300", "5 min");
    add(list, "600", "10 min");
    add(list, "1800", "30 min");
    add(list, "3600", "1 h");
    list.manual = true;
  } else if (key == "pin.unlock") {
    for (const char* minutes : {"1", "5", "60"}) add(list, minutes, std::string(minutes) + " min");
  } else if (key == "screen.brightness") {
    for (int percent = 10; percent <= 100; percent += 10) add(list, std::to_string(percent), std::to_string(percent) + " %");
  } else if (key == "screen.animations") {
    add(list, "on", {}, "value_on");
    add(list, "off", {}, "value_off");
  } else if (key == "time.ntp") {
    for (const char* host : {"pool.ntp.org", "europe.pool.ntp.org", "es.pool.ntp.org", "time.google.com", "time.cloudflare.com", "time.windows.com"}) add(list, host);
    list.manual = true;
  } else if (key == "eth.mask" || key == "wifi.mask") {
    add(list, "255.255.255.0", "255.255.255.0  /24");
    add(list, "255.255.0.0", "255.255.0.0  /16");
    add(list, "255.0.0.0", "255.0.0.0  /8");
    add(list, "255.255.254.0", "255.255.254.0  /23");
    add(list, "255.255.252.0", "255.255.252.0  /22");
    add(list, "255.255.255.128", "255.255.255.128  /25");
    list.manual = true;
  } else if (key == "time.zone") {
    for (const tz::Zone& zone : tz::kZones) add(list, zone.id, zone.label);
  } else if (key == "language") {
    // each by its own name
    for (std::size_t i = 0; i < text::kLanguages.size(); ++i) add(list, text::kLanguages[i], text::kLanguageNames[i]);
  } else {
    return list;
  }
  for (std::size_t i = 0; i < list.items.size(); ++i) {
    if (list.items[i].value == current) {
      list.selected = i;
      return list;
    }
  }
  // not in the list: it is shown as it is, first, so that choosing nothing else keeps it
  list.items.insert(list.items.begin(), Choice{std::string(current), current.empty() ? std::string("-") : std::string(current), std::string()});
  list.selected = 0;
  return list;
}

}  // namespace armor::solarhmi::choices
