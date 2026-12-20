// ARMOR-NODE-SOLAR-HMI - the time zones the screen can be set to: the name the setup page shows and the rule the clock follows (a POSIX TZ string, with its own change to summer time).
// A short list of the common ones, the same in every language (the names are the cities). Pure: tested on a computer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <array>
#include <cstddef>
#include <string_view>

namespace armor::solarhmi::tz {

struct Zone {
  std::string_view id;      // what is kept in flash
  std::string_view label;   // what the page shows
  std::string_view posix;   // the rule for setenv("TZ", ...)
};

constexpr std::string_view kDefaultZone = "Europe/Madrid";

constexpr std::array<Zone, 27> kZones{{
    {"UTC", "UTC", "UTC0"},
    {"Europe/London", "London", "GMT0BST,M3.5.0/1,M10.5.0"},
    {"Europe/Lisbon", "Lisbon", "WET0WEST,M3.5.0/1,M10.5.0"},
    {"Atlantic/Canary", "Canary Islands", "WET0WEST,M3.5.0/1,M10.5.0"},
    {"Europe/Madrid", "Madrid", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Paris", "Paris", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Berlin", "Berlin", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Rome", "Rome", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Athens", "Athens", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {"Europe/Moscow", "Moscow", "MSK-3"},
    {"America/New_York", "New York", "EST5EDT,M3.2.0,M11.1.0"},
    {"America/Chicago", "Chicago", "CST6CDT,M3.2.0,M11.1.0"},
    {"America/Denver", "Denver", "MST7MDT,M3.2.0,M11.1.0"},
    {"America/Los_Angeles", "Los Angeles", "PST8PDT,M3.2.0,M11.1.0"},
    {"America/Mexico_City", "Mexico City", "CST6"},
    {"America/Bogota", "Bogota", "<-05>5"},
    {"America/Argentina/Buenos_Aires", "Buenos Aires", "<-03>3"},
    {"America/Sao_Paulo", "Sao Paulo", "<-03>3"},
    {"Africa/Johannesburg", "Johannesburg", "SAST-2"},
    {"Asia/Dubai", "Dubai", "<+04>-4"},
    {"Asia/Kolkata", "India", "IST-5:30"},
    {"Asia/Bangkok", "Bangkok", "<+07>-7"},
    {"Asia/Shanghai", "Shanghai", "CST-8"},
    {"Asia/Tokyo", "Tokyo", "JST-9"},
    {"Australia/Sydney", "Sydney", "AEST-10AEDT,M10.1.0,M4.1.0/3"},
    {"Pacific/Auckland", "Auckland", "NZST-12NZDT,M9.5.0,M4.1.0/3"},
    {"Pacific/Honolulu", "Honolulu", "HST10"},
}};

// The zone of an id, or the default one for anything that is not in the list.
inline const Zone& find(std::string_view id) {
  for (const Zone& zone : kZones)
    if (zone.id == id) return zone;
  for (const Zone& zone : kZones)
    if (zone.id == kDefaultZone) return zone;
  return kZones[0];
}

inline bool known(std::string_view id) {
  for (const Zone& zone : kZones)
    if (zone.id == id) return true;
  return false;
}

}  // namespace armor::solarhmi::tz
