// ARMOR-NODE-SOLAR-HMI - what the screen keeps in flash: the server and the account it reads with, the language, the Wi-Fi network, the two switches (reading the server, updating) and the
// record of the PIN. Everything starts empty and off. Written as one JSON document; its passwords and the salt and hash of the PIN are sealed by the board (core/secret_seal.hpp) before it
// is stored. A document that cannot be read gives the empty settings, never half of them.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "admin_sources.hpp"
#include "audio_plan.hpp"
#include "battery_level.hpp"
#include "gateway_rescue.hpp"
#include "json.hpp"
#include "link_backoff.hpp"
#include "pin_gate.hpp"
#include "screen_watchdog.hpp"
#include "server_pin.hpp"
#include "solar_view.hpp"
#include "time_zones.hpp"
#include "wifi_cover.hpp"

namespace armor::solarhmi {

// The address of one interface: DHCP, or a fixed one typed by hand.
struct IpSettings {
  bool dhcp = true;
  std::string ip, mask, gateway, dns;   // only read when dhcp is off; gateway and dns may be empty
};

struct PanelConfig {
  std::string host;                 // "" until set up
  int port = 18080;
  bool tls = false;
  std::string fingerprint;          // 64 hexadecimal digits of the server's certificate, or ""
  std::string user;
  std::string password;
  std::string language = "en";
  bool link_on = false;             // read the server
  bool wifi_on = false;             // only in an image built with Wi-Fi
  std::string ssid;
  std::string wifi_password;
  std::string ssid2;                // the backup network (core/wifi_fallback.hpp); "" : none
  std::string wifi_password2;
  std::string wifi_prefer = "auto"; // which of the two networks the screen stays on while it can join it: "auto" (the main one first), "main" or "backup" (core/wifi_fallback.hpp); used at once
  bool public_on = false;           // a public address of the server, used when the house one does not answer (core/server_route.hpp); off by default
  std::string public_host;
  int public_port = 443;            // always HTTPS
  std::string public_fingerprint;   // of the certificate of the public address, or ""
  std::string public_password;      // only for a public address with its own certificate
  bool battery_on = false;          // the battery on the connector of the board is read and shown (core/battery_level.hpp); off by default: a screen with none must not show one
  int battery_capacity_mah = battery::kDefaultCapacityMah;
  int battery_low = battery::kDefaultLowPercent;           // percent that warns; 0: never
  int battery_calibration = 1000;                          // thousandths the voltage read is multiplied by
  std::string battery_curve = battery::kDefaultCurve;      // "mV:percent,..."
  bool sound_on = true;             // the beeps of an alarm, a question and a cut in the chain (core/audio_plan.hpp); off: mute
  bool voice_on = false;            // also the recorded messages of the microSD card; off by default
  bool voice_orders = false;        // a button on the screen records one spoken order and asks the server to write it down (core/voice_link.hpp); off by default
  bool sound_repeat = false;        // a spoken alarm is said again while it lasts, as main/voice_config.json sets it (only with sound and voice_on); off by default
  bool view_bank = false;           // the charts of the whole battery bank (core/bank_history.hpp); off by default
  bool view_topology = false;       // the page that shows what belongs to what in the energy installation (core/topology_data.hpp); off by default
  bool alert_silence = false;       // battery notices may be silenced from the screen, with a question and the PIN (core/notice_silence.hpp); off by default
  int volume = sound::kDefaultVolume;
  bool update_on = false;           // accept the "update" command of the serial console
  int screen_off_s = 300;           // seconds without a touch before the picture is switched off; 0: never
  bool watchdog_guard = true;       // the task watchdog set to panic over the drawing task, and the Wi-Fi search in a task of its own (core/screen_watchdog.hpp); on by default, off: as it was before
  int watchdog_s = 30;              // seconds the drawing task may stop before the board restarts (10 to 120)
  bool rescue_on = false;           // with a fixed address and no answer from the gateway, open a temporary rescue Wi-Fi network (core/gateway_rescue.hpp); off by default
  int rescue_s = gatewayrescue::kDefaultAfterS;   // seconds of silence before it opens (120 to 3600)
  bool update_check = true;         // look once a day for a newer signed image on GitHub and say so; installing is always a person's touch
  IpSettings ethernet;              // the cable
  IpSettings wifi_net;              // the radio
  std::string time_zone = std::string(tz::kDefaultZone);   // an id of core/time_zones.hpp
  std::string ntp = "pool.ntp.org";                        // the server the clock is set from
  bool web_on = false;              // the web access (core/web_api.hpp)
  bool web_http = true;             // with the access on: also over plain HTTP on port 80, the same pages as HTTPS (off: HTTPS only)
  std::string web_sources;          // the networks that may use it, "" for the private ones of a house (core/admin_sources.hpp)
  bool web_edit = false;            // with the access on: a signed-in browser may also change settings (switched only at the screen or on the console)
  int screen_brightness = 80;       // the backlight while the picture is on, in percent (kMinBrightness to 100)
  bool animations = true;           // things move on the screen (energy flow, sun, battery, soft pulse, transitions, start-up picture)
  bool sd_on = false;               // use the microSD card of the board (main/sd_card.hpp); off by default: it shares its controller with the radio
  bool demo = false;                // demonstration mode (core/demo_plant.hpp): made-up readings, the link to the server is not started; read at the start
  bool can_ack = false;             // the CAN checker acknowledges the frames it hears (normal mode, nothing is ever sent); off: listen only
  bool export_passwords = false;    // an export to the card may also carry the passwords, encrypted with a passphrase (core/config_backup.hpp); off by default, switched only at the screen or on the console
  bool push_on = false;             // ARMOR Studio may push a firmware image to this screen (POST /api/v1/update/push, core/push_gate.hpp); off by default, switched only at the screen or on the console, never from the web
  bool service_local = false;       // the battery service mode may be opened and closed at the screen itself (core/service_session.hpp); off by default, separate from the server's switch
  bool service_admin = false;       // the screen asks for an ARMOR administrator's name and PIN to hand over the orders that retire or move a battery; off by default
  int service_voltage_mv = 500;     // a battery that rejoins a group with more difference than this to the others is told (it only warns; 50 to 5000)
  int service_reminder_min = 60;    // a session past its time is reminded on the screen every so many minutes, never as an alert (5 to 1440)
  int service_default_min = 60;     // the time a session is opened for, and what "keep waiting" adds (5 to 1440)
  int pin_unlock_min = 5;           // how long the settings stay open after the PIN: 1, 5 or 60 minutes, with or without touches
  int pin_attempts = 3;             // wrong PINs before the first lock (1 to 10); read at the start
  int pin_lock_s = 60;              // the first lock, in seconds (10 to 3600); each following one doubles up to fifteen minutes; read at the start
  bool battery_orders = false;      // send the order that resets the counters of a battery; off by default, turned on only at the screen with the PIN (never from the console or the web)
  bool wifi_ps = false;             // the radio sleeps between beacons to save power (the power save of the Wi-Fi); off by default, because a screen on the wall is powered and the sleep drops and delays packets; read at the start
  bool diag_heap = false;           // diagnostic: every half minute the whole heap is walked and the first corrupt block is logged; read at the start; costs CPU and stops the other tasks a moment
  bool wifi_ht20 = true;           // the radio uses a 20 MHz channel on 2.4 GHz (more robust in a busy band); off: the driver chooses; read at the start
  int alarm_forget_s = 60;          // how long an alarm may be away before its "seen for" time starts again (10 to 3600 seconds); a reading that was missed is not a new alarm
  int link_backoff_s = backoff::kDefaultCapS;   // the longest wait between two turns of the reading link while the server does not answer (2 to 60 seconds)
  std::string wifi_bars = cover::kDefaultBars;  // the four signal levels (dBm) that make 1 to 4 bars of the coverage icon, "-85,-75,-67,-55"
  int wifi_hysteresis_db = cover::kHysteresisDb;   // a bar of the coverage icon is lost only when the signal is this many dB under its level (0 to 10); gained as soon as it reaches it
  // The levels at which the screen tells a cell, a temperature or a charge as a warning or an alarm (whole units, so that the file and the console read the same); the starting values are the
  // ones the screen had fixed in its code (core/solar_view.hpp, Thresholds).
  int alarm_cell_high_mv = 3550;    // a cell above this is too high (3000 to 4500 mV; lithium iron phosphate)
  int alarm_cell_low_mv = 2900;     // a cell below this is too low (2000 to 3500 mV; under the high one)
  int alarm_spread_mv = 100;        // the gap between the highest and the lowest cell above which the cells are out of balance (10 to 1000 mV)
  int alarm_temp_high_c = 55;       // a battery hotter than this is out of range (20 to 100 degrees C)
  int alarm_temp_low_c = 0;         // a battery colder than this is out of range (-40 to 20 degrees C; under the high one)
  int alarm_soc_low_percent = 20;   // a charge at or below this is low (0 to 50 percent)

  bool server_ready() const { return !host.empty() && !user.empty() && !password.empty(); }
};

// Another server or account is somebody else to send an order to: the switch of the orders goes off, and the password kept for the old one is not offered to the new one unless a new one came with the change.
// The same rule for a change made at the screen or on the console as for one from the web or from a file.
inline void settle_moved_server(const PanelConfig& before, PanelConfig& after) {
  const bool pinned_moved = !before.fingerprint.empty() && after.fingerprint != before.fingerprint;
  const bool moved = after.host != before.host || after.port != before.port || after.user != before.user || (before.tls && !after.tls) || pinned_moved;
  if (!moved || before.host.empty()) return;   // the first server typed is not a move
  after.battery_orders = false;
  if (after.password == before.password) after.password.clear();
}

// The levels the pages colour and the alarms use, from the settings (the starting values are the ones of a Thresholds made without arguments).
inline Thresholds thresholds_of(const PanelConfig& config) {
  Thresholds out;
  out.cell_high_v = config.alarm_cell_high_mv / 1000.0;
  out.cell_low_v = config.alarm_cell_low_mv / 1000.0;
  out.spread_warn_mv = config.alarm_spread_mv;
  out.temp_high_c = config.alarm_temp_high_c;
  out.temp_low_c = config.alarm_temp_low_c;
  out.soc_low_percent = config.alarm_soc_low_percent;
  return out;
}

// The times the settings can stay open after the PIN.
inline bool valid_unlock_minutes(int minutes) { return minutes == 1 || minutes == 5 || minutes == 60; }

// The rules of the PIN session as the settings file gives them (the other figures of the policy keep their usual values).
inline PinPolicy pin_policy(const PanelConfig& config) {
  PinPolicy policy;
  policy.session_ms = static_cast<std::int64_t>(config.pin_unlock_min) * 60000;
  policy.idle_ms = policy.session_ms;   // no shorter end for lack of touches: the PIN is asked once
  policy.attempts = static_cast<unsigned>(config.pin_attempts);
  policy.lock_ms = static_cast<std::int64_t>(config.pin_lock_s) * 1000;
  return policy;
}

constexpr std::size_t kMaxHost = 128, kMaxUser = 64, kMaxPassword = 128, kMaxSsid = 32, kMaxWifiPassword = 63;
constexpr int kMaxScreenOff = 86400;   // a day: more is the same as never
constexpr int kMinBrightness = 10;     // below it the picture cannot be read, and nobody could set it back

// An IPv4 address as four numbers from 0 to 255 separated by dots, nothing else.
inline bool ipv4_value(std::string_view text, std::uint32_t& out) {
  std::uint32_t value = 0;
  int parts = 0;
  std::size_t at = 0;
  while (at <= text.size()) {
    std::size_t end = text.find('.', at);
    if (end == std::string_view::npos) end = text.size();
    const std::string_view part = text.substr(at, end - at);
    if (part.empty() || part.size() > 3) return false;
    int number = 0;
    for (const char c : part) {
      if (c < '0' || c > '9') return false;
      number = number * 10 + (c - '0');
    }
    if (number > 255) return false;
    value = (value << 8) | static_cast<std::uint32_t>(number);
    ++parts;
    if (end == text.size()) break;
    at = end + 1;
  }
  if (parts != 4) return false;
  out = value;
  return true;
}

// A subnet mask: ones and then zeros, with at least one of each.
inline bool netmask_value(std::string_view text, std::uint32_t& out) {
  std::uint32_t mask = 0;
  if (!ipv4_value(text, mask) || mask == 0 || mask == 0xFFFFFFFFu) return false;
  const std::uint32_t inverted = ~mask;
  if ((inverted & (inverted + 1)) != 0) return false;   // the zeros must be the low bits
  out = mask;
  return true;
}

// Whether the fixed address of an interface can be used: the address and the mask are good, the gateway (when there is one) is in the same subnet and the DNS is an address.
// An interface that cannot use its fixed address falls back to DHCP, never to half of it.
inline bool fixed_usable(const IpSettings& settings) {
  if (settings.dhcp) return false;
  std::uint32_t ip = 0, mask = 0, other = 0;
  if (!ipv4_value(settings.ip, ip) || !netmask_value(settings.mask, mask)) return false;
  if (ip == 0 || (ip & ~mask) == 0 || (ip | mask) == 0xFFFFFFFFu) return false;   // not the network address nor the broadcast one
  if (!settings.gateway.empty() && (!ipv4_value(settings.gateway, other) || (other & mask) != (ip & mask) || other == ip)) return false;
  if (!settings.dns.empty() && !ipv4_value(settings.dns, other)) return false;
  return true;
}

inline bool known_language(std::string_view code) {
  for (const char* known : {"en", "es", "de", "fr", "it", "ja", "zh", "pt"})
    if (code == known) return true;
  return false;
}

// A host name or an address: nothing that could change the meaning of the address it is put into.
inline bool valid_host(std::string_view host) {
  if (host.empty() || host.size() > kMaxHost) return false;
  for (const char c : host)
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-')) return false;
  return true;
}

// What one stored text may take in the settings flash, its terminator included: the most NVS keeps in one string.
constexpr std::size_t kMaxStoredText = 4000;

// The version of the saved settings: a future change of the meaning of a field raises it and moves the old value over in `migrated_settings`.
constexpr int kSettingsVersion = 1;
// Settings saved by an older version, brought to this one. Version 0 is a text without a version: every field it has means what it means today.
inline void migrated_settings(int /*from*/, PanelConfig& /*config*/) {}

inline std::string config_json(const PanelConfig& config) {
  json::Writer w;
  w.begin_object()
      .field("v", kSettingsVersion)
      .field("host", config.host)
      .field("port", config.port)
      .field("tls", config.tls)
      .field("fingerprint", config.fingerprint)
      .field("user", config.user)
      .field("password", config.password)
      .field("language", config.language)
      .field("link_on", config.link_on)
      .field("wifi_on", config.wifi_on)
      .field("ssid", config.ssid)
      .field("wifi_password", config.wifi_password)
      .field("ssid2", config.ssid2)
      .field("wifi_password2", config.wifi_password2)
      .field("wifi_prefer", config.wifi_prefer)
      .field("public_on", config.public_on)
      .field("public_host", config.public_host)
      .field("public_port", config.public_port)
      .field("public_fingerprint", config.public_fingerprint)
      .field("public_password", config.public_password)
      .field("battery_on", config.battery_on)
      .field("battery_capacity_mah", config.battery_capacity_mah)
      .field("battery_low", config.battery_low)
      .field("battery_calibration", config.battery_calibration)
      .field("battery_curve", config.battery_curve)
      .field("sound_on", config.sound_on)
      .field("voice_on", config.voice_on)
      .field("voice_orders", config.voice_orders)
      .field("sound_repeat", config.sound_repeat)
      .field("view_bank", config.view_bank)
      .field("view_topology", config.view_topology)
      .field("alert_silence", config.alert_silence)
      .field("volume", config.volume)
      .field("update_on", config.update_on)
      .field("screen_off_s", config.screen_off_s)
      .field("update_check", config.update_check)
      .field("watchdog_guard", config.watchdog_guard)
      .field("watchdog_s", config.watchdog_s)
      .field("rescue_on", config.rescue_on)
      .field("rescue_s", config.rescue_s)
      .field("eth_dhcp", config.ethernet.dhcp)
      .field("eth_ip", config.ethernet.ip)
      .field("eth_mask", config.ethernet.mask)
      .field("eth_gw", config.ethernet.gateway)
      .field("eth_dns", config.ethernet.dns)
      .field("wifi_dhcp", config.wifi_net.dhcp)
      .field("wifi_ip", config.wifi_net.ip)
      .field("wifi_mask", config.wifi_net.mask)
      .field("wifi_gw", config.wifi_net.gateway)
      .field("wifi_dns", config.wifi_net.dns)
      .field("time_zone", config.time_zone)
      .field("ntp", config.ntp)
      .field("web_on", config.web_on)
      .field("web_http", config.web_http)
      .field("web_sources", config.web_sources)
      .field("web_edit", config.web_edit)
      .field("screen_brightness", config.screen_brightness)
      .field("animations", config.animations)
      .field("pin_unlock_min", config.pin_unlock_min)
      .field("pin_attempts", config.pin_attempts)
      .field("pin_lock_s", config.pin_lock_s)
      .field("battery_orders", config.battery_orders)
      .field("demo", config.demo)
      .field("sd_on", config.sd_on)
      .field("export_passwords", config.export_passwords)
      .field("can_ack", config.can_ack)
      .field("push_on", config.push_on)
      .field("service_local", config.service_local)
      .field("service_admin", config.service_admin)
      .field("service_voltage_mv", config.service_voltage_mv)
      .field("service_reminder_min", config.service_reminder_min)
      .field("service_default_min", config.service_default_min)
      .field("wifi_ps", config.wifi_ps)
      .field("wifi_ht20", config.wifi_ht20)
      .field("diag_heap", config.diag_heap)
      .field("alarm_forget_s", config.alarm_forget_s)
      .field("link_backoff_s", config.link_backoff_s)
      .field("wifi_bars", config.wifi_bars)
      .field("wifi_hysteresis_db", config.wifi_hysteresis_db)
      .field("alarm_cell_high_mv", config.alarm_cell_high_mv)
      .field("alarm_cell_low_mv", config.alarm_cell_low_mv)
      .field("alarm_spread_mv", config.alarm_spread_mv)
      .field("alarm_temp_high_c", config.alarm_temp_high_c)
      .field("alarm_temp_low_c", config.alarm_temp_low_c)
      .field("alarm_soc_low_percent", config.alarm_soc_low_percent)
      .end_object();
  return w.str();
}

inline PanelConfig read_config(std::string_view text) {
  PanelConfig config;
  json::Value document;
  if (!json::parse(text, document) || !document.is_object()) return config;
  const auto bounded = [&document](std::string_view name, std::size_t most) {
    std::string value = document.string_or(name, "");
    if (value.size() > most) value.clear();
    return value;
  };
  migrated_settings(static_cast<int>(document.integer_or("v", 0, 0, 1000000)), config);
  config.host = bounded("host", kMaxHost);
  if (!config.host.empty() && !valid_host(config.host)) config.host.clear();
  config.port = static_cast<int>(document.integer_or("port", 18080, 1, 65535));
  config.tls = document.bool_or("tls", false);
  config.fingerprint = server_pin::normalize(document.string_or("fingerprint", ""));
  config.user = bounded("user", kMaxUser);
  config.password = bounded("password", kMaxPassword);
  config.language = document.string_or("language", "en");
  if (!known_language(config.language)) config.language = "en";
  config.link_on = document.bool_or("link_on", false);
  config.wifi_on = document.bool_or("wifi_on", false);
  config.ssid = bounded("ssid", kMaxSsid);
  config.wifi_password = bounded("wifi_password", kMaxWifiPassword);
  config.ssid2 = bounded("ssid2", kMaxSsid);
  config.wifi_password2 = bounded("wifi_password2", kMaxWifiPassword);
  config.wifi_prefer = document.string_or("wifi_prefer", "auto");   // a document of an older image has none; anything but main or backup is "auto"
  if (config.wifi_prefer != "main" && config.wifi_prefer != "backup") config.wifi_prefer = "auto";
  config.public_on = document.bool_or("public_on", false);
  config.public_host = bounded("public_host", kMaxHost);
  if (!config.public_host.empty() && !valid_host(config.public_host)) config.public_host.clear();
  config.public_port = static_cast<int>(document.integer_or("public_port", 443, 1, 65535));
  config.public_fingerprint = server_pin::normalize(document.string_or("public_fingerprint", ""));
  config.public_password = bounded("public_password", kMaxPassword);
  config.battery_on = document.bool_or("battery_on", false);
  config.battery_capacity_mah = static_cast<int>(document.integer_or("battery_capacity_mah", battery::kDefaultCapacityMah, battery::kMinCapacityMah, battery::kMaxCapacityMah));
  config.battery_low = static_cast<int>(document.integer_or("battery_low", battery::kDefaultLowPercent, 0, battery::kMaxLowPercent));
  config.battery_calibration = static_cast<int>(document.integer_or("battery_calibration", 1000, battery::kMinCalibration, battery::kMaxCalibration));
  config.battery_curve = bounded("battery_curve", 160);
  battery::Curve curve;
  if (!battery::read_curve(config.battery_curve, curve)) config.battery_curve = battery::kDefaultCurve;
  config.sound_on = document.bool_or("sound_on", true);
  config.voice_on = document.bool_or("voice_on", false);
  config.voice_orders = document.bool_or("voice_orders", false);
  config.sound_repeat = document.bool_or("sound_repeat", false);
  config.view_bank = document.bool_or("view_bank", false);
  config.view_topology = document.bool_or("view_topology", false);
  config.alert_silence = document.bool_or("alert_silence", false);
  config.volume = static_cast<int>(document.integer_or("volume", sound::kDefaultVolume, 0, 100));
  config.update_on = document.bool_or("update_on", false);
  // a document written by an older image has none of the two: they take their defaults
  config.screen_off_s = static_cast<int>(document.integer_or("screen_off_s", 300, 0, kMaxScreenOff));
  config.update_check = document.bool_or("update_check", true);
  config.watchdog_guard = document.bool_or("watchdog_guard", true);   // a document with no value (an older image) gets the guard: it is on by default
  config.watchdog_s = static_cast<int>(document.integer_or("watchdog_s", 30, 10, 120));
  config.rescue_on = document.bool_or("rescue_on", false);
  config.rescue_s = static_cast<int>(document.integer_or("rescue_s", gatewayrescue::kDefaultAfterS, gatewayrescue::kMinAfterS, gatewayrescue::kMaxAfterS));
  const auto address_of = [&document](std::string_view name, bool mask) {
    const std::string value = document.string_or(name, "");
    std::uint32_t ignored = 0;
    return value.size() <= 15 && (mask ? netmask_value(value, ignored) : ipv4_value(value, ignored)) ? value : std::string();   // what is not an address is not kept
  };
  config.ethernet = {document.bool_or("eth_dhcp", true), address_of("eth_ip", false), address_of("eth_mask", true), address_of("eth_gw", false), address_of("eth_dns", false)};
  config.time_zone = document.string_or("time_zone", std::string(tz::kDefaultZone));
  if (!tz::known(config.time_zone)) config.time_zone = std::string(tz::kDefaultZone);
  config.ntp = bounded("ntp", kMaxHost);
  if (config.ntp.empty() || !valid_host(config.ntp)) config.ntp = "pool.ntp.org";
  config.wifi_net = {document.bool_or("wifi_dhcp", true), address_of("wifi_ip", false), address_of("wifi_mask", true), address_of("wifi_gw", false), address_of("wifi_dns", false)};
  config.web_on = document.bool_or("web_on", false);
  config.web_http = document.bool_or("web_http", true);
  config.web_sources = document.string_or("web_sources", "");
  config.web_edit = document.bool_or("web_edit", false);
  config.screen_brightness = static_cast<int>(document.integer_or("screen_brightness", 80, kMinBrightness, 100));
  config.animations = document.bool_or("animations", true);
  const int unlock = static_cast<int>(document.integer_or("pin_unlock_min", 5, 1, 60));
  config.pin_unlock_min = valid_unlock_minutes(unlock) ? unlock : 5;
  config.pin_attempts = static_cast<int>(document.integer_or("pin_attempts", 3, 1, 10));
  config.pin_lock_s = static_cast<int>(document.integer_or("pin_lock_s", 60, 10, 3600));
  config.battery_orders = document.bool_or("battery_orders", false);
  config.demo = document.bool_or("demo", false);
  config.sd_on = document.bool_or("sd_on", false);
  config.export_passwords = document.bool_or("export_passwords", false);
  config.can_ack = document.bool_or("can_ack", false);
  config.push_on = document.bool_or("push_on", false);
  config.service_local = document.bool_or("service_local", false);
  config.service_admin = document.bool_or("service_admin", false);
  config.service_voltage_mv = static_cast<int>(document.integer_or("service_voltage_mv", 500, 50, 5000));
  config.service_reminder_min = static_cast<int>(document.integer_or("service_reminder_min", 60, 5, 1440));
  config.service_default_min = static_cast<int>(document.integer_or("service_default_min", 60, 5, 1440));
  // the Wi-Fi and link settings: a document of an older image has none and gets the defaults; a value out of range or not readable is the default too
  config.wifi_ps = document.bool_or("wifi_ps", false);
  config.wifi_ht20 = document.bool_or("wifi_ht20", true);
  config.diag_heap = document.bool_or("diag_heap", false);
  config.alarm_forget_s = static_cast<int>(document.integer_or("alarm_forget_s", 60, 10, 3600));
  config.link_backoff_s = static_cast<int>(document.integer_or("link_backoff_s", backoff::kDefaultCapS, backoff::kMinCapS, backoff::kMaxCapS));
  config.wifi_bars = bounded("wifi_bars", 40);
  cover::Bars bars;
  if (!cover::read_bars(config.wifi_bars, bars)) config.wifi_bars = cover::kDefaultBars;
  else config.wifi_bars = cover::bars_text(bars);
  // the levels of the alarms: a value out of its range or not a whole number is its starting value; a low level that is not under its high one puts that pair back to the starting values
  config.wifi_hysteresis_db = static_cast<int>(document.integer_or("wifi_hysteresis_db", cover::kHysteresisDb, 0, 10));
  config.alarm_cell_high_mv = static_cast<int>(document.integer_or("alarm_cell_high_mv", 3550, 3000, 4500));
  config.alarm_cell_low_mv = static_cast<int>(document.integer_or("alarm_cell_low_mv", 2900, 2000, 3500));
  config.alarm_spread_mv = static_cast<int>(document.integer_or("alarm_spread_mv", 100, 10, 1000));
  config.alarm_temp_high_c = static_cast<int>(document.integer_or("alarm_temp_high_c", 55, 20, 100));
  config.alarm_temp_low_c = static_cast<int>(document.integer_or("alarm_temp_low_c", 0, -40, 20));
  config.alarm_soc_low_percent = static_cast<int>(document.integer_or("alarm_soc_low_percent", 20, 0, 50));
  if (config.alarm_cell_low_mv >= config.alarm_cell_high_mv) { config.alarm_cell_high_mv = 3550; config.alarm_cell_low_mv = 2900; }
  if (config.alarm_temp_low_c >= config.alarm_temp_high_c) { config.alarm_temp_high_c = 55; config.alarm_temp_low_c = 0; }
  if (!adminsrc::valid_list(config.web_sources)) {   // a list that cannot be read never becomes "everybody": the access goes off
    config.web_sources.clear();
    config.web_on = false;
  }
  return config;
}

namespace detail {

template <std::size_t N>
std::string hex_of(const std::array<std::uint8_t, N>& bytes) {
  return server_pin::to_hex(bytes.data(), bytes.size());
}

template <std::size_t N>
bool bytes_of(std::string_view hex, std::array<std::uint8_t, N>& out) {
  if (hex.size() != 2 * N) return false;
  for (std::size_t i = 0; i < N; ++i) {
    const int high = server_pin::hex_value(hex[2 * i]), low = server_pin::hex_value(hex[2 * i + 1]);
    if (high < 0 || low < 0) return false;
    out[i] = static_cast<std::uint8_t>((high << 4) | low);
  }
  return true;
}

}  // namespace detail

inline std::string pin_json(const PinRecord& record) {
  json::Writer w;
  w.begin_object().field("set", record.set);
  if (record.set)
    w.field("pin_salt", detail::hex_of(record.salt))
        .field("iterations", static_cast<long long>(record.iterations))
        .field("pin_hash", detail::hex_of(record.digest))
        .field("failures", static_cast<long long>(record.failures));
  w.end_object();
  return w.str();
}

// False when a record says there is a PIN and it cannot be read: the caller then keeps the screen locked instead of taking it for a screen without a PIN.
inline bool read_pin(std::string_view text, PinRecord& out) {
  out = PinRecord{};
  json::Value document;
  if (!json::parse(text, document) || !document.is_object()) return false;
  if (!document.bool_or("set", false)) return true;
  PinRecord record;
  record.set = true;
  record.iterations = static_cast<std::uint32_t>(document.integer_or("iterations", 0, 1, 1000000));
  record.failures = static_cast<unsigned>(document.integer_or("failures", 0, 0, 1000000));
  if (record.iterations == 0 || !detail::bytes_of(document.string_or("pin_salt", ""), record.salt) || !detail::bytes_of(document.string_or("pin_hash", ""), record.digest)) return false;
  out = record;
  return true;
}

}  // namespace armor::solarhmi
