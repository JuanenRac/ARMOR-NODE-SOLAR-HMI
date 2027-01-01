// ARMOR-NODE-SOLAR-HMI - what a signed-in browser may change: the same settings as the screen and the console, with the same checks (core/panel_console.hpp). A secret is never given
// back, only whether it is set. Nothing changes while `web.edit` is off, and a change is taken as a whole or not at all. No hardware: main/web_panel.cpp sends and receives these.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "admin_sources.hpp"
#include "json.hpp"
#include "panel_config.hpp"
#include "panel_console.hpp"
#include "time_zones.hpp"

namespace armor::solarhmi::web {

// The settings a browser reads and writes. The PIN, the web account and `web.edit` are not among them: they stay at the screen and on the console.
constexpr const char* kPlainKeys[] = {
    "server.host", "server.port", "server.tls", "server.fingerprint", "server.user", "link",
    "wifi", "wifi.ssid", "eth.dhcp", "eth.ip", "eth.mask", "eth.gw", "eth.dns", "wifi.dhcp", "wifi.ip", "wifi.mask", "wifi.gw", "wifi.dns",
    "language", "screen.off", "screen.brightness", "screen.animations", "time.zone", "time.ntp", "update.check", "watchdog", "watchdog.seconds", "rescue", "rescue.seconds",
    "web", "web.http", "web.sources",
    // added later, at the end: the first tables stay the start of this one
    "server.public", "server.public.host", "server.public.port", "server.public.fingerprint", "wifi2.ssid",
    "battery", "battery.capacity", "battery.low", "battery.calibration", "battery.curve", "sound", "sound.voice", "sound.volume", "can.ack",
    "wifi.prefer",
    // the levels of the alarms, the rest of the radio and the link, what the pages and the sound add, and the times of the battery service mode. Not here: the PIN and its rules, and
    // the switches that let the screen act (battery orders and service mode, silencing a notice, spoken orders), which are turned on at the screen or on the console.
    "alarm.cell_high", "alarm.cell_low", "alarm.spread", "alarm.temp_high", "alarm.temp_low", "alarm.soc_low", "alarm.forget", "wifi.powersave", "wifi.ht20", "wifi.bars",
    "wifi.hysteresis", "link.backoff", "sound.repeat", "view.bank", "view.topology", "service.voltage", "service.reminder", "service.minutes"};
constexpr const char* kSecretKeys[] = {"server.password", "wifi.password", "wifi2.password", "server.public.password"};

// The secret itself (screen_value only says whether one is set).
inline const std::string& secret_of(const PanelConfig& config, std::string_view key) {
  return key == "server.password" ? config.password : key == "wifi.password" ? config.wifi_password : key == "wifi2.password" ? config.wifi_password2 : config.public_password;
}

inline bool plain_key(std::string_view key) {
  for (const char* known : kPlainKeys)
    if (key == known) return true;
  return false;
}
inline bool secret_key(std::string_view key) {
  for (const char* known : kSecretKeys)
    if (key == known) return true;
  return false;
}

inline std::string config_values_json(const PanelConfig& config) {
  json::Writer w;
  w.begin_object().field("edit", config.web_edit);
  w.key("values").begin_object();
  for (const char* key : kPlainKeys) w.field(key, screen_value(config, key));
  w.end_object();
  w.key("secrets").begin_object();
  for (const char* key : kSecretKeys) w.field(key, !screen_value(config, key).empty());
  w.end_object();
  w.key("zones").begin_array();
  for (const tz::Zone& zone : tz::kZones) w.begin_object().field("id", zone.id).field("label", zone.label).end_object();
  w.end_array().end_object();
  return w.str();
}

struct Change {
  int status = 200;         // 200, 400, 403 or 500
  std::string error;        // "" when taken
  std::string key;          // the setting that was refused
  bool restart = false;     // something that is only used after a restart changed
};

// Whether a setting is used at once (the rest at the next start).
inline bool applies_at_once(std::string_view key) {
  return key.substr(0, 7) == "battery" || key.substr(0, 5) == "sound" || key == "language" || key == "screen.off" || key == "screen.brightness" || key == "screen.animations" || key == "time.zone" || key == "web" || key == "web.http" || key == "web.sources" || key == "wifi.prefer";
}

// `body` is {"values":{key:text, ...}}. For a text setting "" clears it; for a secret "" leaves it as it was and "-" clears it. `source` is the address of the browser, so that a list
// of allowed networks that would shut it out is refused.
inline Change apply_change(PanelConfig& config, std::string_view body, std::uint32_t source) {
  if (!config.web_edit) return {403, "edit_off", "", false};
  json::Value document;
  if (!json::parse(body, document) || !document.is_object()) return {400, "invalid", "", false};
  const json::Value* values = document.get("values");
  if (values == nullptr || !values->is_object()) return {400, "invalid", "", false};
  PanelConfig next = config;
  bool restart = false;
  // two limits that are checked against each other (the low and the high one) may only be taken in one order: a plain setting refused once is tried again after the others
  std::vector<std::size_t> waiting;
  const auto retry = [&]() -> std::string {
    for (bool moved = true; moved && !waiting.empty();) {
      moved = false;
      for (std::size_t w = 0; w < waiting.size();) {
        const std::string& key = values->names[waiting[w]];
        if (!screen_set(next, key, values->items[waiting[w]].text)) {
          ++w;
          continue;
        }
        if (!applies_at_once(key)) restart = true;
        waiting.erase(waiting.begin() + static_cast<std::ptrdiff_t>(w));
        moved = true;
      }
    }
    return waiting.empty() ? std::string() : values->names[waiting.front()];
  };
  // the plain settings first and the passwords after them, so that a password sent together with a new destination is the one of that destination
  for (int pass = 0; pass < 2; ++pass) {
  if (pass == 1) {
    const std::string refused = retry();
    if (!refused.empty()) return {400, "refused", refused, false};
  }
  for (std::size_t i = 0; i < values->names.size(); ++i) {
    const std::string& key = values->names[i];
    const json::Value& value = values->items[i];
    const bool secret = secret_key(key);
    if ((!secret && !plain_key(key)) || !value.is_string()) return {400, "refused", key, false};
    if (secret != (pass == 1)) continue;
    if (secret && value.text.empty()) continue;
    const std::string before = screen_value(next, key);
    const std::string held = secret ? secret_of(next, key) : std::string();
    if (!screen_set(next, key, value.text)) {
      if (secret) return {400, "refused", key, false};
      waiting.push_back(i);
      continue;
    }
    const bool changed = secret ? held != secret_of(next, key) : before != screen_value(next, key);
    if (changed && !applies_at_once(key)) restart = true;
  }
  }
  if (next.web_sources != config.web_sources && !adminsrc::allowed(source, next.web_sources)) return {400, "would_lock_out", "web.sources", false};
  // another server or account is somebody else to send an order to: the switch goes off and a person at the screen turns it on again
  if (next.host != config.host || next.port != config.port || next.tls != config.tls || next.fingerprint != config.fingerprint || next.user != config.user || next.password != config.password ||
      next.public_on != config.public_on || next.public_host != config.public_host || next.public_port != config.public_port || next.public_fingerprint != config.public_fingerprint ||
      next.public_password != config.public_password)
    next.battery_orders = false;
  config = next;
  return {200, "", "", restart};
}

inline std::string change_json(const Change& change) {
  json::Writer w;
  w.begin_object();
  if (change.error.empty()) {
    w.field("ok", true).field("restart", change.restart);
  } else {
    w.field("error", change.error);
    if (!change.key.empty()) w.field("key", change.key);
  }
  w.end_object();
  return w.str();
}

}  // namespace armor::solarhmi::web
