// ARMOR-NODE-SOLAR-HMI - changing settings from the web access and making a copy of them. The keys and their checks are the ones of the keyboard of the screen and the serial console
// (core/panel_console.hpp). A change is taken whole or not at all; the PIN, the web account and the switch of the console updates are not changed from here; a copy holds no secret.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "admin_sources.hpp"
#include "json.hpp"
#include "panel_config.hpp"
#include "panel_console.hpp"

namespace armor::solarhmi::web {

constexpr std::size_t kMaxEdit = 4096;   // the largest body of a change or of a restored copy

// The keys a browser may change; those marked secret are never written to a copy, and an empty text leaves them as they are.
struct EditKey {
  const char* key;
  bool secret;
};
constexpr EditKey kEditKeys[] = {
    {"server.host", false}, {"server.port", false}, {"server.tls", false}, {"server.fingerprint", false}, {"server.user", false}, {"server.password", true},
    {"link", false},        {"language", false},    {"time.zone", false},  {"time.ntp", false},           {"screen.off", false},  {"update.check", false},
    {"wifi", false},        {"wifi.ssid", false},   {"wifi.password", true},
    {"eth.dhcp", false},    {"eth.ip", false},      {"eth.mask", false},   {"eth.gw", false},             {"eth.dns", false},
    {"wifi.dhcp", false},   {"wifi.ip", false},     {"wifi.mask", false},  {"wifi.gw", false},            {"wifi.dns", false},
    {"web", false},         {"web.sources", false},
};

struct EditAnswer {
  bool ok = false;
  std::string error;   // "invalid", "unknown_key", "value_refused" or "would_lock_out"
  std::string key;     // the one that was refused
};

// `body` is {"set":{"key":"value",...}}. `source` is the address of the browser: a list of allowed addresses that would shut it out is refused. `config` changes only when everything is right.
inline EditAnswer apply_edit(PanelConfig& config, std::string_view body, std::uint32_t source) {
  json::Value document;
  if (body.size() > kMaxEdit || !json::parse(body, document) || !document.is_object()) return {false, "invalid", ""};
  const json::Value* set = document.get("set");
  if (set == nullptr || !set->is_object() || set->items.empty()) return {false, "invalid", ""};
  PanelConfig next = config;
  for (std::size_t i = 0; i < set->items.size(); ++i) {
    const std::string& key = set->names[i];
    const EditKey* known = nullptr;
    for (const EditKey& one : kEditKeys)
      if (key == one.key) known = &one;
    if (known == nullptr) return {false, "unknown_key", key.substr(0, 40)};
    if (!set->items[i].is_string()) return {false, "value_refused", key};
    const std::string& value = set->items[i].text;
    if (known->secret && value.empty()) continue;
    if (!screen_set(next, key, value)) return {false, "value_refused", key};
  }
  if (next.web_sources != config.web_sources && !adminsrc::allowed(source, next.web_sources)) return {false, "would_lock_out", "web.sources"};
  config = next;
  return {true, "", ""};
}

// A copy of the settings, in the shape apply_edit takes back. No password.
inline std::string backup_json(const PanelConfig& config) {
  json::Writer w;
  w.begin_object().field("armor", "solar-hmi-settings").key("set").begin_object();
  for (const EditKey& one : kEditKeys)
    if (!one.secret) w.field(one.key, screen_value(config, one.key));
  w.end_object().end_object();
  return w.str();
}

inline std::string edit_json(const EditAnswer& answer) {
  json::Writer w;
  w.begin_object();
  if (answer.ok) w.field("ok", true).field("restart_required", true);
  else w.field("error", answer.error).field("key", answer.key);
  w.end_object();
  return w.str();
}

}  // namespace armor::solarhmi::web
