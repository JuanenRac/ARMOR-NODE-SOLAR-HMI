// ARMOR-NODE-SOLAR-HMI - what the pages of the web access are told: the figures the screen draws, the network, the settings and what image this is. A secret is never written, only
// whether it is set. No hardware: main/web_panel.cpp sends these.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "json.hpp"
#include "panel_config.hpp"
#include "radio_about.hpp"
#include "solar_data.hpp"
#include "solar_view.hpp"
#include "update_progress.hpp"
#include "web_energy.hpp"
#include "web_solar.hpp"

namespace armor::solarhmi::web {

// What the board knows and the settings do not.
struct BoardFacts {
  std::string ethernet_address, wifi_address;   // "" while there is none
  std::string link_result;                      // what the reading of the server last came to
  std::string update_available, update_state;
  long update_look_age_s = -1;                  // how long ago GitHub was last asked (-1: not yet)
  bool update_checking = false;                 // a look is being made now
  std::string version, board;                   // the version that runs and the build it is (core/update_policy.hpp: board_name)
  std::string update_look_reason;               // why that look failed ("no_answer", "low_memory"...), "" when it worked
  update_progress::Progress progress;           // of an install under way
  std::vector<std::pair<std::string, std::string>> about;   // (name of the fact, value)
  std::vector<radio::Fact> radio;   // the radio chip (core/radio_about.hpp); empty when it was not asked
  std::string server_fw_state, server_fw_version;   // the newer firmware of the ARMOR server
  std::string wifi_using;                           // "" without a backup network; "main" or "backup"
};

namespace detail {

inline void reading(json::Writer& w, std::string_view name, const Reading& value) {
  w.key(name);
  if (value) w.number(*value, 2);
  else w.null();
}

}  // namespace detail

// The totals, each battery and each inverter, and in "view" everything held of each of them, named in `language` (core/web_solar.hpp). In "energy" what moves and the clock view are
// drawn from (core/web_energy.hpp); `animate` is the setting `screen.animations`.
inline std::string solar_json(const Snapshot& snapshot, Link link, std::string_view language = "en", bool animate = true, const Thresholds& limits = Thresholds{}) {
  json::Writer w;
  w.begin_object().field("link", link == Link::kOnline ? "online" : link == Link::kStale ? "stale" : "never");
  const Totals& totals = snapshot.totals;
  w.key("totals").begin_object().field("batteries", totals.batteries).field("inverters", totals.inverters).field("stale", totals.stale);
  detail::reading(w, "pv_w", totals.pv_w);
  detail::reading(w, "load_w", totals.load_w);
  detail::reading(w, "battery_w", totals.battery_w);
  detail::reading(w, "soc_percent", totals.soc_percent);
  detail::reading(w, "energy_kwh", totals.energy_kwh);
  w.end_object();
  w.key("batteries").begin_array();
  for (const Battery& battery : snapshot.batteries) {
    w.begin_object().field("node", battery.node).field("device", battery.device).field("model", battery.model).field("state", battery.state).field("stale", battery.stale)
        .field("example", battery.example).field("alarm", battery.alarm).field("protecting", battery.protecting).field("modules", static_cast<int>(battery.stack.size()));
    detail::reading(w, "soc_percent", battery.soc_percent);
    detail::reading(w, "voltage_v", battery.voltage_v);
    detail::reading(w, "current_a", battery.current_a);
    detail::reading(w, "power_w", battery.power_w);
    w.end_object();
  }
  w.end_array();
  w.key("inverters").begin_array();
  for (const Inverter& inverter : snapshot.inverters) {
    w.begin_object().field("node", inverter.node).field("device", inverter.device).field("mode", inverter.mode).field("stale", inverter.stale).field("example", inverter.example)
        .field("warnings", static_cast<int>(inverter.warnings.size()));
    detail::reading(w, "grid_v", inverter.grid_v);
    detail::reading(w, "out_w", inverter.out_w);
    detail::reading(w, "load_percent", inverter.load_percent);
    detail::reading(w, "battery_v", inverter.battery_v);
    detail::reading(w, "pv_w", inverter.pv_w);
    w.end_object();
  }
  w.end_array();
  w.field("not_shown", static_cast<int>(snapshot.skipped));
  energy_view(w, snapshot, link, language, limits, animate);
  solar_view(w, snapshot, language, limits);
  w.end_object();
  return w.str();
}

inline void address_object(json::Writer& w, std::string_view name, const IpSettings& settings, std::string_view address) {
  w.key(name).begin_object().field("address", address).field("dhcp", settings.dhcp).field("ip", settings.ip).field("mask", settings.mask).field("gateway", settings.gateway)
      .field("dns", settings.dns).end_object();
}

inline std::string network_json(const PanelConfig& config, const BoardFacts& facts) {
  json::Writer w;
  w.begin_object();
  address_object(w, "ethernet", config.ethernet, facts.ethernet_address);
  address_object(w, "wifi", config.wifi_net, facts.wifi_address);
  w.field("wifi_using", facts.wifi_using).field("wifi_on", config.wifi_on).field("ssid", config.ssid).field("wifi_password_set", !config.wifi_password.empty()).end_object();
  return w.str();
}

inline std::string settings_json(const PanelConfig& config, const BoardFacts& facts) {
  json::Writer w;
  w.begin_object().field("host", config.host).field("port", config.port).field("tls", config.tls).field("fingerprint", config.fingerprint).field("user", config.user)
      .field("password_set", !config.password.empty()).field("link_on", config.link_on).field("link", facts.link_result).field("language", config.language)
      .field("time_zone", config.time_zone).field("ntp", config.ntp).field("screen_off_s", config.screen_off_s).field("update_check", config.update_check).field("watchdog_guard", config.watchdog_guard).field("watchdog_s", config.watchdog_s).field("rescue_on", config.rescue_on).field("rescue_s", config.rescue_s)
      .field("web_http", config.web_http).field("web_sources", config.web_sources).end_object();
  return w.str();
}

inline std::string about_json(const BoardFacts& facts) {
  json::Writer w;
  w.begin_object().field("update_available", facts.update_available).field("update_state", facts.update_state)
      .field("look_age_s", static_cast<long long>(facts.update_look_age_s)).field("look_reason", facts.update_look_reason).field("checking", facts.update_checking).field("version", facts.version).field("board", facts.board)
      .field("server_state", facts.server_fw_state).field("server_version", facts.server_fw_version);
  const update_progress::Progress& p = facts.progress;
  w.key("progress").begin_object().field("active", p.phase != update_progress::Phase::kIdle)
      .field("phase", p.phase == update_progress::Phase::kDownload ? "download" : p.phase == update_progress::Phase::kVerify ? "verify" : "")
      .field("percent", p.phase == update_progress::Phase::kDownload ? update_progress::percent(p.done, p.total) : -1).field("kb", static_cast<long long>(p.done / 1024u))
      .field("stalled", p.stalled).end_object();
  w.key("facts").begin_array();
  for (const auto& fact : facts.about) w.begin_object().field("name", fact.first).field("value", fact.second).end_object();
  w.end_array();
  w.key("radio").begin_array();
  for (const radio::Fact& fact : facts.radio) w.begin_object().field("name", fact.name).field("value", fact.value).field("word", fact.word).end_object();
  w.end_array().end_object();
  return w.str();
}

}  // namespace armor::solarhmi::web
