// ARMOR-NODE-SOLAR-HMI - what the web pages say about the board itself: the chips and their firmware, the memory, the application slots and the network. Only what was read: a figure that
// could not be read is left out or told as null. No hardware: main/board_info.cpp fills it in.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "json.hpp"

namespace armor::solarhmi::web {

// The radio chip (ESP32-C6): how its firmware stands against the library of this image, with the same severity as the warning of the start.
// "none": this variant has no Wi-Fi; "not_started": the radio was not needed yet; "no_answer": it did not say.
inline const char* radio_verdict(std::uint32_t host_major, std::uint32_t host_minor, std::uint32_t host_patch, std::uint32_t major, std::uint32_t minor, std::uint32_t patch) {
  if (host_major != major) return "major";
  if (host_minor != minor) return "minor";
  return host_patch != patch ? "patch" : "match";
}

struct Radio {
  std::string state = "none";      // "none", "not_started", "no_answer", "match", "patch", "minor" or "major"
  std::string host, coprocessor;   // versions as "3.1.0", "" when not known
  // the update of the C6 from the screen (core/radio_update.hpp): the version of the signed update on the microSD card ("" none), what the card said (card: "", "off", "no_card",
  // "no_file", "bad", "sign", "same", "unknown" or "ready"), whether it is offered, and where an update is
  std::string image;
  std::string card;
  bool offer = false;
  std::string update = "idle";     // radio::step_name: "idle", "reading", "checking", "asking", "begin", "writing", "ending", "activating", "done" or "failed"
  std::string reason;              // why it failed: a word of the pages ("radio_bad_hash"...)
  long long sent = 0, total = 0;
  bool demo = false;               // made up by the demonstration (core/demo_plant.hpp): never offered
};

struct Interface {
  std::string name;   // "Ethernet" or "Wi-Fi"
  std::string address, mask, gateway, mac;
  std::optional<int> rssi, channel;   // Wi-Fi joined to a network only
};

struct Slot {
  std::string name, version;   // "" for a slot with no image
  bool running = false, next_boot = false;
  std::string state;   // what the boot loader says of it: "valid", "pending", "new", "invalid", "aborted" or ""
};

struct Board {
  std::string chip, version, idf, variant, reset;
  int cores = 0, cpu_mhz = 0;
  long long uptime_s = 0;
  std::uint32_t internal_free = 0, internal_min = 0, internal_largest = 0;
  std::uint32_t psram_total = 0, psram_free = 0, psram_min = 0, psram_largest = 0;
  std::uint32_t flash_bytes = 0;
  std::optional<float> temperature_c;
  std::string local_time, time_zone;   // "" while the clock is not set
  std::string server;                  // "host:port", "" while none is set
  bool server_tls = false;
  std::string link;                    // what the reading of the server last came to
  std::string battery;                 // the battery of the screen as text; "" or "--" while none is read
  Radio radio;
  std::optional<Radio> demo_radio;     // while the demonstration runs: its own radio, beside the real one
  std::vector<Interface> interfaces;
  std::vector<Slot> slots;
};

inline std::string board_json(const Board& b) {
  json::Writer w;
  const auto number = [&w](const char* name, std::uint32_t value) { w.field(name, static_cast<long long>(value)); };
  w.begin_object().field("chip", b.chip).field("cores", b.cores).field("cpu_mhz", b.cpu_mhz).field("version", b.version).field("idf", b.idf).field("variant", b.variant)
      .field("reset", b.reset).field("uptime_s", b.uptime_s);
  w.key("memory").begin_object();
  number("internal_free", b.internal_free);
  number("internal_min", b.internal_min);
  number("internal_largest", b.internal_largest);
  number("psram_total", b.psram_total);
  number("psram_free", b.psram_free);
  number("psram_min", b.psram_min);
  number("psram_largest", b.psram_largest);
  w.end_object();
  number("flash_bytes", b.flash_bytes);
  w.key("temperature_c");
  if (b.temperature_c) w.number(*b.temperature_c, 1);
  else w.null();
  w.field("local_time", b.local_time).field("time_zone", b.time_zone).field("server", b.server).field("server_tls", b.server_tls).field("link", b.link).field("battery", b.battery);
  const auto radio = [&w](const char* name, const Radio& r) {
    w.key(name).begin_object().field("state", r.state).field("host", r.host).field("coprocessor", r.coprocessor).field("image", r.image).field("card", r.card).field("offer", r.offer).field("update", r.update)
        .field("reason", r.reason).field("sent", r.sent).field("total", r.total).field("demo", r.demo).end_object();
  };
  radio("radio", b.radio);
  if (b.demo_radio) radio("demo_radio", *b.demo_radio);
  w.key("interfaces").begin_array();
  for (const Interface& i : b.interfaces) {
    w.begin_object().field("name", i.name).field("address", i.address).field("mask", i.mask).field("gateway", i.gateway).field("mac", i.mac);
    if (i.rssi) w.field("rssi", *i.rssi);
    if (i.channel) w.field("channel", *i.channel);
    w.end_object();
  }
  w.end_array();
  w.key("slots").begin_array();
  for (const Slot& s : b.slots) w.begin_object().field("name", s.name).field("version", s.version).field("running", s.running).field("next_boot", s.next_boot).field("state", s.state).end_object();
  w.end_array().end_object();
  return w.str();
}

}  // namespace armor::solarhmi::web
