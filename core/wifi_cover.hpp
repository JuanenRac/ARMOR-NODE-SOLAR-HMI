// ARMOR-NODE-SOLAR-HMI - the Wi-Fi coverage icon of the header and the figures of the Wi-Fi link on the About page: how many bars a signal is worth (the thresholds are a setting, not
// code), which of the five states the icon is in, and the lines of the About page with the network, the address, the signal, the channel, the cuts and the last answer of the
// server. Pure: nothing here asks the radio; the firmware samples it in a task of its own and hands the figures over. Tested on a computer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace armor::solarhmi::cover {

// A signal (dBm) is worth n bars when it reaches the n-th threshold; the four thresholds grow with the bars. The text form is the one of the setting `wifi.bars`.
constexpr const char* kDefaultBars = "-85,-75,-67,-55";
constexpr int kMostBars = 4;

struct Bars {
  std::array<int, 4> dbm{{-85, -75, -67, -55}};
};

// "-85,-75,-67,-55": four whole numbers from -100 to -20 dBm, each stronger than the one before; spaces around a number are allowed. False for anything else (out is left alone).
inline bool read_bars(std::string_view text, Bars& out) {
  Bars read;
  std::size_t at = 0;
  for (std::size_t i = 0; i < read.dbm.size(); ++i) {
    std::size_t end = text.find(',', at);
    const bool last = i + 1 == read.dbm.size();
    if (last ? end != std::string_view::npos : end == std::string_view::npos) return false;
    if (end == std::string_view::npos) end = text.size();
    std::string_view part = text.substr(at, end - at);
    while (!part.empty() && part.front() == ' ') part.remove_prefix(1);
    while (!part.empty() && part.back() == ' ') part.remove_suffix(1);
    if (part.size() < 2 || part.front() != '-' || part.size() > 4) return false;   // a signal is always below zero
    int value = 0;
    for (const char c : part.substr(1)) {
      if (c < '0' || c > '9') return false;
      value = value * 10 + (c - '0');
    }
    value = -value;
    if (value < -100 || value > -20) return false;
    if (i > 0 && value <= read.dbm[i - 1]) return false;
    read.dbm[i] = value;
    at = end + 1;
  }
  out = read;
  return true;
}

inline std::string bars_text(const Bars& bars) {
  std::string out;
  for (std::size_t i = 0; i < bars.dbm.size(); ++i) out += (i == 0 ? "" : ",") + std::to_string(bars.dbm[i]);
  return out;
}

// 0 to 4. A figure of 0 or above is a radio that has not measured: no bars.
inline int bars_of(int rssi_dbm, const Bars& bars) {
  if (rssi_dbm >= 0) return 0;
  int count = 0;
  for (const int threshold : bars.dbm)
    if (rssi_dbm >= threshold) ++count;
  return count;
}

// The bars with a margin so that a signal on the line between two levels does not flicker: a bar is lost only when the signal is more than `kHysteresisDb` below its level, and
// gained as soon as it reaches it. `previous` is what the icon showed before. A signal not measured (0 or above) is no bars at once.
constexpr int kHysteresisDb = 3;
inline int steady_bars(int rssi_dbm, const Bars& bars, int previous, int margin_db = kHysteresisDb) {
  const int now = bars_of(rssi_dbm, bars);
  if (rssi_dbm >= 0 || now >= previous) return now;
  return bars_of(rssi_dbm + margin_db, bars) >= previous ? previous : now;
}

// What the icon says.
enum class Kind {
  kOff,            // the Wi-Fi is switched off (or this image has no radio): empty bars, struck out in grey
  kDisconnected,   // switched on but not joined to a network: empty bars, struck out in red
  kOk,             // joined, and the server answers (or none is asked): the bars of the signal
  kNoServer,       // joined, but the reading link gets no answer from the server: the bars and a warning
  kEthernet,       // the cable carries the traffic: the cable, not the radio
};

struct Cover {
  Kind kind = Kind::kOff;
  int bars = 0;   // only for kOk and kNoServer
  bool operator==(const Cover& other) const { return kind == other.kind && bars == other.bars; }
  bool operator!=(const Cover& other) const { return !(*this == other); }
};

// `ethernet_up`: the cable has an address (it keeps the default route while it has one). `server_expected`: a server is set up and being read; `server_answers`: its last turn was
// answered recently (the link is not old).
// `previous_bars`: what the icon showed before (-1: nothing, the bars are the signal as it is), for the margin of steady_bars (`margin_db`, the setting wifi.hysteresis).
inline Cover cover_of(bool wifi_on, bool joined, int rssi_dbm, bool ethernet_up, bool server_expected, bool server_answers, const Bars& bars, int previous_bars = -1, int margin_db = kHysteresisDb) {
  Cover out;
  if (ethernet_up) {
    out.kind = Kind::kEthernet;
    return out;
  }
  if (!wifi_on) return out;
  if (!joined) {
    out.kind = Kind::kDisconnected;
    return out;
  }
  out.bars = previous_bars < 0 ? bars_of(rssi_dbm, bars) : steady_bars(rssi_dbm, bars, previous_bars, margin_db);
  out.kind = server_expected && !server_answers ? Kind::kNoServer : Kind::kOk;
  return out;
}

// What the sampling task of the radio last read. Nothing is asked of the radio by whoever reads this.
struct Wifi {
  bool joined = false;
  int rssi = 0;               // dBm, 0 while not known
  int channel = 0;            // 0 while not known
  std::string ssid, address;  // "" while not known
  std::uint32_t reconnects = 0;   // cuts of the network since the start
  int last_reason = 0;            // the code the radio gave for the last cut, 0 for none yet
};

// The words of the standard reasons for a cut, as the radio gives them as numbers.
inline const char* reason_name(int code) {
  switch (code) {
    case 0: return "none yet";
    case 1: return "unspecified";
    case 2: return "authentication expired";
    case 4: return "association expired";
    case 8: return "the access point left";
    case 15: return "4-way handshake timeout";
    case 200: return "beacon timeout";
    case 201: return "network not found";
    case 202: return "authentication failed";
    case 203: return "association failed";
    case 204: return "handshake timeout";
    case 205: return "connection failed";
    default: return "other";
  }
}

constexpr const char* kUnknown = "\xE2\x80\x94";   // the em dash: a value not known

// The lines of the About page, as (word of the label, value). Always the same seven, in the same order; what is not known is a dash. `answer_age_s` is how long ago the server last
// answered, -1 for never.
inline std::vector<std::pair<std::string, std::string>> about_rows(const Wifi& wifi, long long answer_age_s) {
  const auto known = [](const std::string& value) { return value.empty() ? std::string(kUnknown) : value; };
  std::vector<std::pair<std::string, std::string>> rows;
  rows.emplace_back("about_wifi_net", wifi.joined ? known(wifi.ssid) : std::string(kUnknown));
  rows.emplace_back("about_wifi_ip", known(wifi.address));
  rows.emplace_back("about_wifi_signal", wifi.joined && wifi.rssi < 0 ? std::to_string(wifi.rssi) + " dBm" : std::string(kUnknown));
  rows.emplace_back("about_wifi_channel", wifi.joined && wifi.channel > 0 ? std::to_string(wifi.channel) : std::string(kUnknown));
  rows.emplace_back("about_wifi_reconnects", std::to_string(wifi.reconnects));
  rows.emplace_back("about_wifi_cause", wifi.last_reason == 0 ? std::string(kUnknown) : std::to_string(wifi.last_reason) + " " + reason_name(wifi.last_reason));
  rows.emplace_back("about_server_answer", answer_age_s < 0 ? std::string(kUnknown) : std::to_string(answer_age_s) + " s");
  return rows;
}

// One line for the log: the figures a person needs to tell a weak signal from a busy network.
inline std::string log_line(const Wifi& wifi, long long answer_age_s, unsigned failed_turns) {
  std::string out = "wifi " + (wifi.joined ? (wifi.ssid.empty() ? std::string("joined") : wifi.ssid) : std::string("not joined"));
  if (wifi.joined && wifi.rssi < 0) out += " " + std::to_string(wifi.rssi) + " dBm";
  if (wifi.joined && wifi.channel > 0) out += " ch " + std::to_string(wifi.channel);
  out += " | cuts " + std::to_string(wifi.reconnects);
  if (wifi.last_reason != 0) out += " (last " + std::to_string(wifi.last_reason) + ")";
  out += " | server: ";
  out += answer_age_s < 0 ? std::string("never answered") : "last answer " + std::to_string(answer_age_s) + " s ago";
  out += ", failed turns " + std::to_string(failed_turns);
  return out;
}

}  // namespace armor::solarhmi::cover
