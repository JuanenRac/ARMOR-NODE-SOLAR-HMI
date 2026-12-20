// ARMOR-NODE-SOLAR-HMI - what the screen reads of the installation of the energy accounting (GET /api/v1/energy/topology, the answer Studio reads): which inverters are heard by which
// paths, which battery sources make up each group and with which inverters it works, what is heard and belongs to nothing, and what a person should look at. Read only: declaring it
// stays in Studio. The serial numbers the answer carries are never kept.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "json.hpp"

namespace armor::solarhmi {

constexpr const char* kEnergyTopologyPath = "/api/v1/energy/topology";
constexpr std::size_t kMaxPlaces = 32, kMaxSources = 128, kMaxTopologyWarnings = 32;

struct TopologyPlace {
  std::string name;
  std::vector<std::string> members;      // the sources, as "name · node/device"; the first path of an inverter is its principal one
  std::vector<std::string> works_with;   // of a group: the names of its inverters
};

struct TopologyLoose {
  bool battery = false;
  std::string source;
};

struct TopologyWarning {
  std::string code;     // unassigned, serial_changed, moved or silent
  std::string source;
  std::string was;      // of "moved": where it was
};

struct Topology {
  std::string since;    // "2030-01-01 10:00" (the server's time, UTC); "" while nothing was declared
  std::vector<TopologyPlace> inverters, groups;
  std::vector<TopologyLoose> loose;
  std::vector<TopologyWarning> warnings;
};

enum class TopologyError { kNone, kTooBig, kNotJson, kShape };

namespace detail {

inline std::string clean(const std::string& text, std::size_t longest) {
  std::string out;
  for (const char c : text) {
    if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) == 0x7F) continue;
    out += c;
  }
  if (out.size() > longest) {
    std::size_t end = longest;
    while (end > 0 && (static_cast<unsigned char>(out[end]) & 0xC0) == 0x80) --end;   // never half a character
    out.resize(end);
  }
  return out;
}

inline const json::Value* list_in(const json::Value& object, std::string_view name) {
  const json::Value* member = object.is_object() ? object.get(name) : nullptr;
  return member != nullptr && member->is_array() ? member : nullptr;
}

}  // namespace detail

// Reads one answer. On any error `out` is left empty: half an installation is never shown.
inline TopologyError read_topology(std::string_view text, Topology& out) {
  out = Topology{};
  if (text.size() > json::kMaxText) return TopologyError::kTooBig;
  json::Value document;
  if (!json::parse(text, document)) return TopologyError::kNotJson;
  const json::Value* declared = document.is_object() ? document.get("topology") : nullptr;
  if (declared == nullptr || !declared->is_object()) return TopologyError::kShape;
  const json::Value* inverters = detail::list_in(*declared, "inverters");
  const json::Value* groups = detail::list_in(*declared, "groups");
  const json::Value* sources = detail::list_in(document, "sources");
  if (inverters == nullptr || groups == nullptr || sources == nullptr) return TopologyError::kShape;

  std::vector<std::pair<std::string, std::string>> names;   // "kind source" -> the name of the equipment
  for (const json::Value& item : sources->items) {
    if (!item.is_object()) continue;
    const std::string name = detail::clean(item.string_or("name", ""), 60);
    if (!name.empty() && names.size() < kMaxSources) names.emplace_back(item.string_or("kind", "") + " " + item.string_or("source", ""), name);
  }
  const auto shown = [&names](const char* kind, const std::string& source) {
    const std::string key = std::string(kind) + " " + source;
    for (const auto& entry : names)
      if (entry.first == key) return entry.second + " \xC2\xB7 " + detail::clean(source, 100);
    return detail::clean(source, 100);
  };

  std::vector<std::pair<std::string, std::string>> inverter_names;   // id -> name
  const auto place = [&](const json::Value& item, const char* list, const char* kind, std::vector<TopologyPlace>& into) {
    if (!item.is_object() || into.size() >= kMaxPlaces) return;
    TopologyPlace found;
    found.name = detail::clean(item.string_or("name", ""), 60);
    if (const json::Value* members = detail::list_in(item, list))
      for (const json::Value& member : members->items)
        if (member.is_object() && found.members.size() < kMaxSources) found.members.push_back(shown(kind, member.string_or("source", "")));
    if (const json::Value* linked = detail::list_in(item, "inverters"))
      for (const json::Value& id : linked->items)
        for (const auto& entry : inverter_names)
          if (id.is_string() && entry.first == id.text) found.works_with.push_back(entry.second);
    into.push_back(std::move(found));
  };
  for (const json::Value& item : inverters->items) {
    if (item.is_object()) inverter_names.emplace_back(item.string_or("id", ""), detail::clean(item.string_or("name", ""), 60));
    place(item, "paths", "inverter", out.inverters);
  }
  for (const json::Value& item : groups->items) place(item, "members", "battery", out.groups);

  for (const json::Value& item : sources->items) {
    if (!item.is_object() || item.get("owner") != nullptr || out.loose.size() >= kMaxSources) continue;
    TopologyLoose loose;
    loose.battery = item.string_or("kind", "") == "battery";
    const std::string source = item.string_or("source", "");
    // a module of a stack that has an owner as a whole is not loose on its own
    const std::size_t first = source.find('/'), second = first == std::string::npos ? std::string::npos : source.find('/', first + 1);
    bool covered = false;
    if (loose.battery && second != std::string::npos)
      for (const json::Value& other : sources->items)
        if (other.is_object() && other.get("owner") != nullptr && other.string_or("kind", "") == "battery" && other.string_or("source", "") == source.substr(0, second)) covered = true;
    if (covered) continue;
    loose.source = shown(loose.battery ? "battery" : "inverter", source);
    out.loose.push_back(std::move(loose));
  }

  if (const json::Value* warnings = detail::list_in(document, "warnings"))
    for (const json::Value& item : warnings->items) {
      if (!item.is_object() || out.warnings.size() >= kMaxTopologyWarnings) continue;
      TopologyWarning warning;
      warning.code = item.string_or("code", "");
      if (warning.code != "unassigned" && warning.code != "serial_changed" && warning.code != "moved" && warning.code != "silent") continue;
      warning.source = shown(item.string_or("kind", "") == "inverter" ? "inverter" : "battery", item.string_or("source", ""));
      warning.was = detail::clean(item.string_or("was", ""), 100);
      out.warnings.push_back(std::move(warning));
    }

  const std::string from = document.string_or("effective_from", "");
  if (from.size() >= 16 && from[10] == 'T') out.since = from.substr(0, 10) + " " + from.substr(11, 5);
  return TopologyError::kNone;
}

}  // namespace armor::solarhmi
