// ARMOR-NODE-SOLAR-HMI - the lines of the serial console, and the same settings as the keyboard of the screen writes them. Whoever reaches the console
// holds the board and could write any firmware on it, so it asks for nothing; what it must never do is write a password or a PIN back. This file reads a line and changes the settings;
// what it asks of the board (save, restart, a PIN, an update) is answered as an action.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <functional>
#include <string>
#include <string_view>

#include "panel_config.hpp"

namespace armor::solarhmi {

enum class ConsoleAction { kNone, kSave, kHelp, kShow, kSetPin, kForgetPin, kForgetAll, kRestart, kUpdate, kWebAccount, kWebForget, kSlots, kSlotCopy, kSlotSwitch };

struct ConsoleResult {
  ConsoleAction action = ConsoleAction::kNone;
  std::string argument;   // the digits of a new PIN, the address of an update, or the name and password of the web account
  std::string answer;     // what to print; never holds a password or a PIN
};

constexpr std::size_t kMaxLine = 300;

constexpr const char* kConsoleHelp =
    "help | show | restart | forget\n"
    "set server.host NAME | set server.port N | set server.tls on|off | set server.fingerprint HEX|-\n"
    "set server.user NAME | set server.password TEXT | set language en|es|de|fr|it|ja|zh|pt\n"
    "set link on|off | set wifi on|off | set wifi.ssid NAME | set wifi.password TEXT | set update on|off\n"
    "set wifi2.ssid NAME|- | set wifi2.password TEXT (a backup network, used while the main one cannot be joined)\n"
    "set wifi.prefer auto|main|backup (the network to stay on while it can be joined: auto is the main one first; backup keeps the backup network even with a weak signal and falls back to the main one only while it cannot be joined; used at once)\n"
    "set server.public on|off | set server.public.host NAME|- | set server.public.port N | set server.public.fingerprint HEX|- | set server.public.password TEXT|- (HTTPS, when the house address does not answer)\n"
    "set screen.off SECONDS (0: never) | set update.check on|off | set watchdog on|off | set watchdog.seconds 10-120\n"
    "set rescue on|off (a temporary Wi-Fi network when a fixed address gets no answer) | set rescue.seconds 120-3600\n"
    "set eth.dhcp on|off | set eth.ip|eth.mask|eth.gw|eth.dns ADDRESS|-  (the same with wifi.)\n"
    "set time.zone ID (for example Europe/Madrid) | set time.ntp HOST\n"
    "set web on|off (web access, HTTPS) | set web.http on|off (also over plain HTTP, the same pages) | set web.sources LIST|- (for example 192.168.0.0/24; - for the private networks)\n"
    "set web.edit on|off (a signed-in browser may change settings) | set screen.brightness 10-100 | set screen.animations on|off\n"
    "set web.push on|off (ARMOR Studio may push a signed firmware image to the other slot; off by default)\n"
    "set can.ack on|off (the CAN checker acknowledges the frames it hears, so that a battery alone with the screen is heard; no frame is sent; off by default)\n"
    "set wifi.powersave on|off (the radio sleeps between beacons; off by default, it delays and drops packets) | set wifi.ht20 on|off (a 20 MHz channel on 2.4 GHz; on by default) | after 'restart'\n"
    "set diag.heap on|off (diagnostic: walks the whole heap every half minute and logs the first corrupt block; off by default; it costs CPU and stops the other tasks a moment; after 'restart')\n"
    "set wifi.bars DBM,DBM,DBM,DBM (the signal levels of 1 to 4 bars of the coverage icon, each stronger than the last, -100 to -20; default -85,-75,-67,-55)\n"
    "set alarm.forget 10-3600 (the seconds an alarm may be away before its 'seen for' time starts again; default 60)\n"
    "set alarm.cell_high 3000-4500 | set alarm.cell_low 2000-3500 (mV: a cell above the first or under the second is told; the low one stays under the high one; default 3550 and 2900) | set alarm.spread 10-1000 (mV between the highest and the lowest cell; default 100)\n"
    "set alarm.temp_high 20-100 | set alarm.temp_low -40-20 (degrees C of a battery; the low one stays under the high one; default 55 and 0) | set alarm.soc_low 0-50 (percent: a charge at or under it is low; default 20)\n"
    "set wifi.hysteresis 0-10 (dB a signal has to fall under the level of a bar before the icon drops it; default 3)\n"
    "set link.backoff 2-60 (the longest wait in seconds between two turns of the reading link while the server does not answer; default 10)\n"
    "set sd.passwords on|off (an export to the card may also carry the passwords, encrypted with a passphrase; off by default)\n"
    "set demo on|off (demonstration mode: made-up readings marked DEMO, the server is not read; after restart)\n"
    "set sdcard on|off (the microSD card of the board; at once)\n"
    "set battery on|off | set battery.capacity 500-100000 (mAh) | set battery.low 0-50 (percent; 0: no warning) | set battery.calibration 800-1200 | set battery.curve mV:percent,...|-\n"
    "set sound on|off | set sound.voice on|off (spoken messages of the card) | set sound.volume 0-100\n"
    "set sound.repeat on|off (a spoken alarm is said again while it lasts) | set voice.orders on|off (a button that records one spoken order; all off by default)\n"
    "set view.bank on|off | set view.topology on|off | set alerts.silence on|off (silence battery notices from the screen, with the PIN; off by default)\n"
    "set service on|off (the battery service mode may be opened and closed at the screen; off by default)\n"
    "set service.admin on|off (ask for an ARMOR administrator's name and PIN to hand over the orders that retire or move a battery; off by default)\n"
    "set service.voltage 50-5000 (mV a returning battery may differ from its group before it is told) | set service.reminder 5-1440 | set service.minutes 5-1440 (minutes)\n"
    "set pin.unlock 1|5|60 (minutes the settings stay open after the PIN) | set pin.attempts 1-10 (wrong PINs before a lock) | set pin.lock 10-3600 (first lock, seconds; used after 'restart')\n"
    "pin set DIGITS | pin forget | update URL\n"
    "slots | slot copy (the running image into the other slot) | slot switch (start the other slot: only a proved image)\n"
    "web account NAME PASSWORD (the one account of the web access) | web forget\n"
    "Settings are saved at once and used after 'restart'.";

namespace detail {

inline std::string_view trimmed(std::string_view text) {
  while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) text.remove_prefix(1);
  while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r' || text.back() == '\n')) text.remove_suffix(1);
  return text;
}

// The first word of a line; `rest` keeps what follows it, spaces inside included (a password may have them).
inline std::string_view first_word(std::string_view text, std::string_view& rest) {
  const std::size_t space = text.find(' ');
  if (space == std::string_view::npos) {
    rest = std::string_view();
    return text;
  }
  rest = trimmed(text.substr(space + 1));
  return text.substr(0, space);
}

inline bool switch_value(std::string_view value, bool& out) {
  if (value == "on") out = true;
  else if (value == "off") out = false;
  else return false;
  return true;
}

inline bool port_value(std::string_view value, int& out) {
  if (value.empty() || value.size() > 5) return false;
  int number = 0;
  for (const char c : value) {
    if (c < '0' || c > '9') return false;
    number = number * 10 + (c - '0');
  }
  if (number < 1 || number > 65535) return false;
  out = number;
  return true;
}

// Whole seconds from 0 to a day, digits only.
inline bool seconds_value(std::string_view value, int& out) {
  if (value.empty() || value.size() > 5) return false;
  int number = 0;
  for (const char c : value) {
    if (c < '0' || c > '9') return false;
    number = number * 10 + (c - '0');
  }
  if (number > kMaxScreenOff) return false;
  out = number;
  return true;
}

// A whole number from `lowest` to `highest`, with an optional minus sign and digits only.
inline bool whole_value(std::string_view value, int lowest, int highest, int& out) {
  const bool negative = !value.empty() && value.front() == '-';
  const std::string_view digits = negative ? value.substr(1) : value;
  if (digits.empty() || digits.size() > 5) return false;
  int number = 0;
  for (const char c : digits) {
    if (c < '0' || c > '9') return false;
    number = number * 10 + (c - '0');
  }
  if (negative) number = -number;
  if (number < lowest || number > highest) return false;
  out = number;
  return true;
}

inline bool set_value(PanelConfig& config, std::string_view key, std::string_view value) {
  const auto text = [value](std::string& field, std::size_t most) {
    if (value.size() > most) return false;
    field = value == "-" ? std::string() : std::string(value);
    return true;
  };
  if (value.empty()) return false;
  if (key == "server.host") {
    if (value != "-" && !valid_host(value)) return false;
    return text(config.host, kMaxHost);
  }
  if (key == "server.port") return port_value(value, config.port);
  if (key == "server.tls") return switch_value(value, config.tls);
  if (key == "server.fingerprint") {
    if (value == "-") {
      config.fingerprint.clear();
      return true;
    }
    const std::string normal = server_pin::normalize(value);
    if (normal.empty()) return false;
    config.fingerprint = normal;
    return true;
  }
  if (key == "server.user") return text(config.user, kMaxUser);
  if (key == "server.password") return text(config.password, kMaxPassword);
  if (key == "server.public") return switch_value(value, config.public_on);
  if (key == "server.public.password") return text(config.public_password, kMaxPassword);
  if (key == "server.public.host" || key == "server.public.port" || key == "server.public.fingerprint") {
    // another destination: the password typed for the old one is never offered to it
    const std::string host = config.public_host, fingerprint = config.public_fingerprint;
    const int port = config.public_port;
    if (key == "server.public.host") {
      if (value != "-" && !valid_host(value)) return false;
      if (!text(config.public_host, kMaxHost)) return false;
    } else if (key == "server.public.port") {
      if (!port_value(value, config.public_port)) return false;
    } else if (value == "-") {
      config.public_fingerprint.clear();
    } else {
      const std::string normal = server_pin::normalize(value);
      if (normal.empty()) return false;
      config.public_fingerprint = normal;
    }
    if (config.public_host != host || config.public_port != port || config.public_fingerprint != fingerprint) config.public_password.clear();
    return true;
  }
  if (key == "language") {
    if (!known_language(value)) return false;
    config.language = std::string(value);
    return true;
  }
  if (key == "link") return switch_value(value, config.link_on);
  if (key == "demo") return switch_value(value, config.demo);
  if (key == "sdcard") return switch_value(value, config.sd_on);
  if (key == "service") return switch_value(value, config.service_local);
  if (key == "service.admin") return switch_value(value, config.service_admin);
  if (key == "battery") return switch_value(value, config.battery_on);
  if (key == "sound") return switch_value(value, config.sound_on);
  if (key == "sound.voice") return switch_value(value, config.voice_on);
  if (key == "sound.repeat") return switch_value(value, config.sound_repeat);
  if (key == "voice.orders") return switch_value(value, config.voice_orders);
  if (key == "view.bank") return switch_value(value, config.view_bank);
  if (key == "view.topology") return switch_value(value, config.view_topology);
  if (key == "alerts.silence") return switch_value(value, config.alert_silence);
  if (key == "battery.capacity" || key == "battery.low" || key == "battery.calibration" || key == "sound.volume") {
    int number = 0;
    bool digits = !value.empty() && value.size() <= 6;
    for (const char c : value) {
      if (!digits || c < '0' || c > '9') return false;
      number = number * 10 + (c - '0');
    }
    if (!digits) return false;
    const bool capacity = key == "battery.capacity", low = key == "battery.low", calibration = key == "battery.calibration";
    const int least = capacity ? battery::kMinCapacityMah : calibration ? battery::kMinCalibration : 0;
    const int most = capacity ? battery::kMaxCapacityMah : low ? battery::kMaxLowPercent : calibration ? battery::kMaxCalibration : 100;
    if (number < least || number > most) return false;
    (capacity ? config.battery_capacity_mah : low ? config.battery_low : calibration ? config.battery_calibration : config.volume) = number;
    return true;
  }
  if (key == "battery.curve") {
    battery::Curve curve;
    if (value == "-") config.battery_curve = battery::kDefaultCurve;
    else if (value.size() <= 160 && battery::read_curve(value, curve)) config.battery_curve = std::string(value);
    else return false;
    return true;
  }
  if (key == "service.voltage" || key == "service.reminder" || key == "service.minutes") {
    int number = 0;
    const bool volts = key == "service.voltage";
    if (!seconds_value(value, number) || number < (volts ? 50 : 5) || number > (volts ? 5000 : 1440)) return false;
    (volts ? config.service_voltage_mv : key == "service.reminder" ? config.service_reminder_min : config.service_default_min) = number;
    return true;
  }
  if (key == "pin.unlock") {
    int minutes = 0;
    if (!seconds_value(value, minutes) || !valid_unlock_minutes(minutes)) return false;
    config.pin_unlock_min = minutes;
    return true;
  }
  if (key == "pin.attempts" || key == "pin.lock") {
    int number = 0;
    const bool tries = key == "pin.attempts";
    if (!seconds_value(value, number) || number < (tries ? 1 : 10) || number > (tries ? 10 : 3600)) return false;
    (tries ? config.pin_attempts : config.pin_lock_s) = number;
    return true;
  }
  if (key == "wifi") return switch_value(value, config.wifi_on);
  if (key == "wifi.ssid") return text(config.ssid, kMaxSsid);
  if (key == "wifi.password") return text(config.wifi_password, kMaxWifiPassword);
  if (key == "wifi2.ssid") return text(config.ssid2, kMaxSsid);
  if (key == "wifi2.password") return text(config.wifi_password2, kMaxWifiPassword);
  if (key == "wifi.prefer") {   // the network the screen stays on while it can join it; used at once
    if (value != "auto" && value != "main" && value != "backup" && value != "-") return false;
    config.wifi_prefer = value == "-" ? std::string("auto") : std::string(value);
    return true;
  }
  if (key == "update") return switch_value(value, config.update_on);
  if (key == "screen.off") return seconds_value(value, config.screen_off_s);
  if (key == "update.check") return switch_value(value, config.update_check);
  if (key == "watchdog") return switch_value(value, config.watchdog_guard);
  if (key == "watchdog.seconds") {
    int seconds = 0;
    if (!seconds_value(value, seconds) || !screenwatch::timeout_valid(seconds)) return false;
    config.watchdog_s = seconds;
    return true;
  }
  if (key == "rescue") return switch_value(value, config.rescue_on);
  if (key == "rescue.seconds") {
    int seconds = 0;
    if (!seconds_value(value, seconds) || !gatewayrescue::after_valid(seconds)) return false;
    config.rescue_s = seconds;
    return true;
  }
  if (key == "web") return switch_value(value, config.web_on);
  if (key == "web.http") return switch_value(value, config.web_http);
  if (key == "web.edit") return switch_value(value, config.web_edit);
  if (key == "web.push") return switch_value(value, config.push_on);
  if (key == "sd.passwords") return switch_value(value, config.export_passwords);
  if (key == "can.ack") return switch_value(value, config.can_ack);
  // the radio and the reading link (these come before the address of the radio below, which takes every other key that starts with "wifi.")
  if (key == "wifi.powersave") return switch_value(value, config.wifi_ps);
  if (key == "wifi.ht20") return switch_value(value, config.wifi_ht20);
  if (key == "diag.heap") return switch_value(value, config.diag_heap);
  if (key == "wifi.bars") {
    cover::Bars bars;
    if (!cover::read_bars(value, bars)) return false;
    config.wifi_bars = cover::bars_text(bars);
    return true;
  }
  // the levels of the alarms; a low level has to stay under its high one
  if (key == "alarm.cell_high") {
    int mv = 0;
    if (!whole_value(value, 3000, 4500, mv) || mv <= config.alarm_cell_low_mv) return false;
    config.alarm_cell_high_mv = mv;
    return true;
  }
  if (key == "alarm.cell_low") {
    int mv = 0;
    if (!whole_value(value, 2000, 3500, mv) || mv >= config.alarm_cell_high_mv) return false;
    config.alarm_cell_low_mv = mv;
    return true;
  }
  if (key == "alarm.spread") return whole_value(value, 10, 1000, config.alarm_spread_mv);
  if (key == "alarm.temp_high") {
    int degrees = 0;
    if (!whole_value(value, 20, 100, degrees) || degrees <= config.alarm_temp_low_c) return false;
    config.alarm_temp_high_c = degrees;
    return true;
  }
  if (key == "alarm.temp_low") {
    int degrees = 0;
    if (!whole_value(value, -40, 20, degrees) || degrees >= config.alarm_temp_high_c) return false;
    config.alarm_temp_low_c = degrees;
    return true;
  }
  if (key == "alarm.soc_low") return whole_value(value, 0, 50, config.alarm_soc_low_percent);
  if (key == "wifi.hysteresis") return whole_value(value, 0, 10, config.wifi_hysteresis_db);
  if (key == "alarm.forget") {
    int seconds = 0;
    if (!seconds_value(value, seconds) || seconds < 10 || seconds > 3600) return false;
    config.alarm_forget_s = seconds;
    return true;
  }
  if (key == "link.backoff") {
    int seconds = 0;
    if (!seconds_value(value, seconds) || seconds < backoff::kMinCapS || seconds > backoff::kMaxCapS) return false;
    config.link_backoff_s = seconds;
    return true;
  }
  if (key == "screen.animations") return switch_value(value, config.animations);
  if (key == "screen.brightness") {
    int percent = 0;
    if (!seconds_value(value, percent) || percent < kMinBrightness || percent > 100) return false;
    config.screen_brightness = percent;
    return true;
  }
  if (key == "web.sources") {
    if (value != "-" && !adminsrc::valid_list(value)) return false;
    return text(config.web_sources, adminsrc::kMaxText);
  }
  if (key == "time.zone") {
    if (!tz::known(value)) return false;
    config.time_zone = std::string(value);
    return true;
  }
  if (key == "time.ntp") {
    if (!valid_host(value)) return false;
    config.ntp = std::string(value);
    return true;
  }
  // the address of an interface: eth.dhcp, eth.ip, eth.mask, eth.gw, eth.dns and the same with wifi.
  IpSettings* side = key.substr(0, 4) == "eth." ? &config.ethernet : key.substr(0, 5) == "wifi." ? &config.wifi_net : nullptr;
  if (side != nullptr) {
    const std::string_view part = key.substr(key.find('.') + 1);
    if (part == "dhcp") return switch_value(value, side->dhcp);
    std::string* target = part == "ip" ? &side->ip : part == "mask" ? &side->mask : part == "gw" ? &side->gateway : part == "dns" ? &side->dns : nullptr;
    if (target == nullptr) return false;
    if (value == "-") {   // clears it
      target->clear();
      return true;
    }
    std::uint32_t ignored = 0;
    if (!(part == "mask" ? netmask_value(value, ignored) : ipv4_value(value, ignored))) return false;
    *target = std::string(value);
    return true;
  }
  return false;
}

}  // namespace detail

// The settings as the console shows them: a secret is only said to be set or not.
inline std::string config_summary(const PanelConfig& config, bool pin_set) {
  const auto on = [](bool value) { return value ? "on" : "off"; };
  const auto held = [](const std::string& secret) { return secret.empty() ? "not set" : "set"; };
  const auto said = [](const std::string& value) { return value.empty() ? std::string("-") : value; };
  std::string out;
  out += "server " + said(config.host) + " port " + std::to_string(config.port) + " tls " + on(config.tls) + " fingerprint " + said(config.fingerprint) + "\n";
  out += "user " + said(config.user) + " password " + held(config.password) + "\n";
  out += "language " + config.language + " link " + on(config.link_on) + " update " + on(config.update_on) + "\n";
  out += "wifi " + std::string(on(config.wifi_on)) + " ssid " + said(config.ssid) + " password " + held(config.wifi_password) + "\n";
  out += "backup wifi " + said(config.ssid2) + " password " + held(config.wifi_password2) + " use " + config.wifi_prefer + "\n";
  out += "public address " + std::string(on(config.public_on)) + " " + said(config.public_host) + " port " + std::to_string(config.public_port) + " fingerprint " + said(config.public_fingerprint) + " password " + held(config.public_password) + "\n";
  out += "screen off after " + std::to_string(config.screen_off_s) + " s (0: never) update check " + on(config.update_check) + "\n";
  out += "watchdog " + std::string(on(config.watchdog_guard)) + " after " + std::to_string(config.watchdog_s) + " s (restarts a frozen screen)\n";
  out += "wifi power save " + std::string(on(config.wifi_ps)) + " 20 MHz channel " + on(config.wifi_ht20) + " bars at " + config.wifi_bars + " dBm (margin " + std::to_string(config.wifi_hysteresis_db) + " dB), heap check " + on(config.diag_heap) + ", link backoff up to " + std::to_string(config.link_backoff_s) + " s\n";
  out += "alarm levels: cell " + std::to_string(config.alarm_cell_low_mv) + " to " + std::to_string(config.alarm_cell_high_mv) + " mV, spread " + std::to_string(config.alarm_spread_mv) + " mV, temperature " + std::to_string(config.alarm_temp_low_c) + " to " + std::to_string(config.alarm_temp_high_c) + " C, low charge " + std::to_string(config.alarm_soc_low_percent) + " %\n";
  out += "rescue network " + std::string(on(config.rescue_on)) + " after " + std::to_string(config.rescue_s) + " s (a fixed address that gets no answer)\n";
  const auto side = [&](const char* name, const IpSettings& s) {
    return std::string(name) + " dhcp " + on(s.dhcp) + " ip " + said(s.ip) + " mask " + said(s.mask) + " gateway " + said(s.gateway) + " dns " + said(s.dns) + (s.dhcp || fixed_usable(s) ? "" : " (not usable: DHCP is used)") + "\n";
  };
  out += side("ethernet", config.ethernet) + side("wifi", config.wifi_net);
  out += "time zone " + config.time_zone + " ntp " + config.ntp + "\n";
  out += std::string("web ") + on(config.web_on) + " http " + on(config.web_http) + " sources " + (config.web_sources.empty() ? std::string("private networks") : config.web_sources) + "\n";
  out += "web changes " + std::string(on(config.web_edit)) + " studio push " + on(config.push_on) + " brightness " + std::to_string(config.screen_brightness) + " % animations " + on(config.animations) + "\n";
  out += std::string("demo ") + on(config.demo) + " sdcard " + on(config.sd_on) + " service " + on(config.service_local) + " service admin " + on(config.service_admin) + " export passwords " + on(config.export_passwords) + " can ack " + on(config.can_ack) + "\n";
  out += std::string("battery ") + on(config.battery_on) + " capacity " + std::to_string(config.battery_capacity_mah) + " mAh low " + std::to_string(config.battery_low) + " % calibration " + std::to_string(config.battery_calibration) + "\n";
  out += std::string("sound ") + on(config.sound_on) + " voice " + on(config.voice_on) + " volume " + std::to_string(config.volume) + "\n";
  out += std::string("voice orders ") + on(config.voice_orders) + " spoken repeat " + on(config.sound_repeat) + " bank view " + on(config.view_bank) + " topology view " + on(config.view_topology) +
         " silence from the screen " + on(config.alert_silence) + "\n";
  out += std::string("battery orders ") + on(config.battery_orders) + " (turned on only at the screen, with the PIN)\n";
  out += std::string("pin ") + (pin_set ? "set" : "not set");
  return out;
}

// ---- the keyboard of the screen ----
// Who may change settings by touch: somebody with the PIN session open, or anybody while the screen is new (no PIN, and no server set up when it started).
inline bool setup_allowed(bool pin_set, bool pin_session, bool configured) { return pin_session || (!pin_set && !configured); }

// A screen with a server set up and no PIN: the setup is closed and nobody has a PIN to open it. The screen then offers to create the first PIN (typed twice, core/pin_gate.hpp
// check_new_pin), which opens the session. A screen that has a PIN keeps its lock; a forgotten PIN is taken away only at the serial console (`pin forget`).
inline bool offer_new_pin(bool pin_set, bool pin_session, bool configured) { return !pin_set && !setup_allowed(pin_set, pin_session, configured); }

// The PIN is asked once, on the way into the menu of the settings; while its session is open no section asks again.
inline bool ask_pin_on_settings(bool pin_set, bool pin_session) { return pin_set && !pin_session; }

// What a field of the setup page shows. A secret is never given back: "*" when it is set.
inline std::string screen_value(const PanelConfig& config, std::string_view key) {
  const auto on = [](bool value) { return std::string(value ? "on" : "off"); };
  if (key == "server.host") return config.host;
  if (key == "server.port") return std::to_string(config.port);
  if (key == "server.tls") return on(config.tls);
  if (key == "server.fingerprint") return config.fingerprint;
  if (key == "server.user") return config.user;
  if (key == "server.password") return config.password.empty() ? "" : "*";
  if (key == "wifi.ssid") return config.ssid;
  if (key == "wifi.password") return config.wifi_password.empty() ? "" : "*";
  if (key == "wifi2.ssid") return config.ssid2;
  if (key == "wifi2.password") return config.wifi_password2.empty() ? "" : "*";
  if (key == "wifi.prefer") return config.wifi_prefer;
  if (key == "server.public") return on(config.public_on);
  if (key == "server.public.host") return config.public_host;
  if (key == "server.public.port") return std::to_string(config.public_port);
  if (key == "server.public.fingerprint") return config.public_fingerprint;
  if (key == "server.public.password") return config.public_password.empty() ? "" : "*";
  if (key == "language") return config.language;
  if (key == "link") return on(config.link_on);
  if (key == "wifi") return on(config.wifi_on);
  if (key == "screen.off") return std::to_string(config.screen_off_s);
  if (key == "update.check") return on(config.update_check);
  if (key == "watchdog") return on(config.watchdog_guard);
  if (key == "watchdog.seconds") return std::to_string(config.watchdog_s);
  if (key == "rescue") return on(config.rescue_on);
  if (key == "rescue.seconds") return std::to_string(config.rescue_s);
  if (key == "time.zone") return config.time_zone;
  if (key == "time.ntp") return config.ntp;
  if (key == "web") return on(config.web_on);
  if (key == "web.http") return on(config.web_http);
  if (key == "web.edit") return on(config.web_edit);
  if (key == "web.push") return on(config.push_on);
  if (key == "sd.passwords") return on(config.export_passwords);
  if (key == "can.ack") return on(config.can_ack);
  if (key == "wifi.powersave") return on(config.wifi_ps);
  if (key == "wifi.ht20") return on(config.wifi_ht20);
  if (key == "diag.heap") return on(config.diag_heap);
  if (key == "wifi.bars") return config.wifi_bars;
  if (key == "alarm.forget") return std::to_string(config.alarm_forget_s);
  if (key == "alarm.cell_high") return std::to_string(config.alarm_cell_high_mv);
  if (key == "alarm.cell_low") return std::to_string(config.alarm_cell_low_mv);
  if (key == "alarm.spread") return std::to_string(config.alarm_spread_mv);
  if (key == "alarm.temp_high") return std::to_string(config.alarm_temp_high_c);
  if (key == "alarm.temp_low") return std::to_string(config.alarm_temp_low_c);
  if (key == "alarm.soc_low") return std::to_string(config.alarm_soc_low_percent);
  if (key == "wifi.hysteresis") return std::to_string(config.wifi_hysteresis_db);
  if (key == "link.backoff") return std::to_string(config.link_backoff_s);
  if (key == "screen.brightness") return std::to_string(config.screen_brightness);
  if (key == "screen.animations") return on(config.animations);
  if (key == "demo") return on(config.demo);
  if (key == "sdcard") return on(config.sd_on);
  if (key == "service") return on(config.service_local);
  if (key == "service.admin") return on(config.service_admin);
  if (key == "battery") return on(config.battery_on);
  if (key == "battery.capacity") return std::to_string(config.battery_capacity_mah);
  if (key == "battery.low") return std::to_string(config.battery_low);
  if (key == "battery.calibration") return std::to_string(config.battery_calibration);
  if (key == "battery.curve") return config.battery_curve;
  if (key == "sound") return on(config.sound_on);
  if (key == "sound.voice") return on(config.voice_on);
  if (key == "sound.repeat") return on(config.sound_repeat);
  if (key == "voice.orders") return on(config.voice_orders);
  if (key == "view.bank") return on(config.view_bank);
  if (key == "view.topology") return on(config.view_topology);
  if (key == "alerts.silence") return on(config.alert_silence);
  if (key == "sound.volume") return std::to_string(config.volume);
  if (key == "service.voltage") return std::to_string(config.service_voltage_mv);
  if (key == "service.reminder") return std::to_string(config.service_reminder_min);
  if (key == "service.minutes") return std::to_string(config.service_default_min);
  if (key == "pin.unlock") return std::to_string(config.pin_unlock_min);
  if (key == "pin.attempts") return std::to_string(config.pin_attempts);
  if (key == "pin.lock") return std::to_string(config.pin_lock_s);
  if (key == "web.sources") return config.web_sources;
  const IpSettings* side = key.substr(0, 4) == "eth." ? &config.ethernet : key.substr(0, 5) == "wifi." && key != "wifi.ssid" && key != "wifi.password" ? &config.wifi_net : nullptr;
  if (side != nullptr) {
    const std::string_view part = key.substr(key.find('.') + 1);
    if (part == "dhcp") return on(side->dhcp);
    if (part == "ip") return side->ip;
    if (part == "mask") return side->mask;
    if (part == "gw") return side->gateway;
    if (part == "dns") return side->dns;
  }
  return "";
}

// The switch of the orders to a battery. It has no key of the console nor of the web access: turning it on takes a PIN and the session that PIN opened at the screen.
inline bool set_battery_orders(PanelConfig& config, bool on, bool pin_set, bool pin_session) {
  if (on && !(pin_set && pin_session)) return false;
  config.battery_orders = on;
  return true;
}

// How a change made at the screen ended.
enum class Applied { kApplied, kRefused, kNotSaved };

// The switch of the battery orders turned from the screen, and kept. Turning it off holds from this moment on, whether it can be saved or not; turning it on only counts once it is saved.
// `stop` is called at once when it is turned off.
inline Applied keep_battery_orders(PanelConfig& config, bool on, bool pin_set, bool pin_session, const std::function<bool(const PanelConfig&)>& save, const std::function<void()>& stop) {
  PanelConfig next = config;
  if (!set_battery_orders(next, on, pin_set, pin_session)) return Applied::kRefused;
  if (!on) {
    config.battery_orders = false;
    stop();
  }
  if (!save(next)) return Applied::kNotSaved;
  config = next;
  return Applied::kApplied;
}

// A value typed or touched on the screen, checked like a line of the console. An empty text clears a text field. The switch of the updates stays on the console, where the
// address of an update is typed.
inline bool screen_set(PanelConfig& config, std::string_view key, std::string_view value) {
  if (key == "update" || value.size() > kMaxLine) return false;
  return detail::set_value(config, key, value.empty() ? std::string_view("-") : value);
}

// One value set and kept: it is changed in a copy, saved, and only then does the configuration in use change. A value that could not be saved is not left looking set.
inline Applied apply_setting(PanelConfig& config, std::string_view key, std::string_view value, const std::function<bool(const PanelConfig&)>& save) {
  PanelConfig next = config;
  if (!screen_set(next, key, value)) return Applied::kRefused;
  settle_moved_server(config, next);
  if (!save(next)) return Applied::kNotSaved;
  config = next;
  return Applied::kApplied;
}

// One line. A line that is not understood changes nothing.
inline ConsoleResult console_line(PanelConfig& config, std::string_view line) {
  ConsoleResult result;
  line = detail::trimmed(line);
  if (line.empty()) return result;
  if (line.size() > kMaxLine) {
    result.answer = "line too long";
    return result;
  }
  std::string_view rest;
  const std::string_view command = detail::first_word(line, rest);
  if (command == "help" && rest.empty()) {
    result.action = ConsoleAction::kHelp;
    result.answer = kConsoleHelp;
  } else if (command == "show" && rest.empty()) {
    result.action = ConsoleAction::kShow;
  } else if (command == "slots" && rest.empty()) {
    result.action = ConsoleAction::kSlots;
  } else if (command == "slot" && rest == "copy") {
    result.action = ConsoleAction::kSlotCopy;
  } else if (command == "slot" && rest == "switch") {
    result.action = ConsoleAction::kSlotSwitch;
  } else if (command == "restart" && rest.empty()) {
    result.action = ConsoleAction::kRestart;
    result.answer = "restarting";
  } else if (command == "forget" && rest.empty()) {
    config = PanelConfig{};
    result.action = ConsoleAction::kForgetAll;
    result.answer = "all settings and the PIN are forgotten";
  } else if (command == "pin") {
    std::string_view digits;
    const std::string_view what = detail::first_word(rest, digits);
    if (what == "forget" && digits.empty()) {
      result.action = ConsoleAction::kForgetPin;
    } else if (what == "set" && !digits.empty()) {
      result.action = ConsoleAction::kSetPin;
      result.argument = std::string(digits);
    } else {
      result.answer = "use: pin set DIGITS | pin forget";
    }
  } else if (command == "web") {
    std::string_view account;
    const std::string_view what = detail::first_word(rest, account);
    if (what == "forget" && account.empty()) {
      result.action = ConsoleAction::kWebForget;
    } else if (what == "account" && account.find(' ') != std::string_view::npos) {
      result.action = ConsoleAction::kWebAccount;
      result.argument = std::string(account);
    } else {
      result.answer = "use: web account NAME PASSWORD | web forget";
    }
  } else if (command == "update") {
    if (!config.update_on) result.answer = "updating is off: set update on";
    else if (!(rest.substr(0, 7) == "http://" || rest.substr(0, 8) == "https://") || rest.find(' ') != std::string_view::npos) result.answer = "use: update http://... or https://...";
    else {
      result.action = ConsoleAction::kUpdate;
      result.argument = std::string(rest);
    }
  } else if (command == "set") {
    std::string_view value;
    const std::string_view key = detail::first_word(rest, value);
    const PanelConfig before = config;
    if (detail::set_value(config, key, value)) {
      settle_moved_server(before, config);
      result.action = ConsoleAction::kSave;
      result.answer = "saved " + std::string(key);
    } else {
      result.answer = "not a setting or not a value it takes (help)";
    }
  } else {
    result.answer = "unknown command (help)";
  }
  return result;
}

}  // namespace armor::solarhmi
