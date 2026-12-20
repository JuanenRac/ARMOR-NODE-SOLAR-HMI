// ARMOR-NODE-SOLAR-HMI - the checker: the five lists a person chooses from (make, model, protocol, port, speed), each one narrowing the next, and the choice that is remembered.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The usual value is always the first of its list. Protocol: the one of the model, then the other readers of the same make, then those of the same family. Port and speed: what the reader
// admits, and nothing else; a choice that is not admitted (an old one that was kept, for example) goes back to the usual value. Nothing here sends anything. No LVGL: tested on a computer.
#pragma once
#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "tester_catalog.hpp"

namespace armor::solarhmi::tester::choice {

struct Choice {
  std::size_t equipment = 0;        // an index of kEquipment
  const char* protocol = "";        // a key of kProtocols
  Port port = Port::kRs485;
  int baud = 0;                     // CAN: kbit/s
};

inline Kind kind_of(std::size_t equipment) { return protocol(kEquipment[equipment].protocol)->kind; }

// The makes of a kind, each one once, in the order of the catalogue.
inline std::vector<std::string_view> brands(Kind kind) {
  std::vector<std::string_view> out;
  for (std::size_t i = 0; i < kEquipmentCount; ++i) {
    if (kind_of(i) != kind) continue;
    if (std::find(out.begin(), out.end(), std::string_view(kEquipment[i].brand)) == out.end()) out.push_back(kEquipment[i].brand);
  }
  return out;
}

// The models (indexes of kEquipment) of a make.
inline std::vector<std::size_t> models(Kind kind, std::string_view brand) {
  std::vector<std::size_t> out;
  for (std::size_t i = 0; i < kEquipmentCount; ++i)
    if (kind_of(i) == kind && brand == kEquipment[i].brand) out.push_back(i);
  return out;
}

// A make whose every model comes from a community description is marked as not verified.
inline bool unverified(Kind kind, std::string_view brand) {
  const std::vector<std::size_t> list = models(kind, brand);
  return std::all_of(list.begin(), list.end(), [](std::size_t i) { return kEquipment[i].source == Source::kCommunity; });
}

inline std::string_view family(std::string_view key) { return key.substr(0, key.find('-')); }

inline std::vector<const char*> protocols(std::size_t equipment) {
  std::vector<const char*> out;
  const ProtocolInfo* usual = protocol(kEquipment[equipment].protocol);
  const auto add = [&out](const char* key) {
    for (const char* k : out) if (k == key) return;
    out.push_back(key);
  };
  add(usual->key);
  for (const std::size_t i : models(usual->kind, kEquipment[equipment].brand)) add(protocol(kEquipment[i].protocol)->key);
  for (const ProtocolInfo& p : kProtocols)
    if (p.kind == usual->kind && family(p.key) == family(usual->key)) add(p.key);
  return out;
}

inline std::vector<Port> ports(std::string_view key) {
  const ProtocolInfo* info = protocol(key);
  if (info == nullptr) return {};
  // a Modbus unit has its registers on whichever serial port the maker fitted; a JK and a JBD are sold with a TTL UART and with an RS485 board
  if (family(key) == "modbus") return {Port::kRs485, Port::kRs232, Port::kTtl};
  if (key == "jk") return {Port::kRs485, Port::kTtl};
  if (key == "jbd") return {Port::kTtl, Port::kRs485};
  return {info->port};
}

inline std::vector<int> speeds(std::string_view key) {
  const ProtocolInfo* info = protocol(key);
  if (info == nullptr) return {};
  std::vector<int> out{info->baud};
  const auto add = [&out](std::initializer_list<int> more) {
    for (const int b : more) if (std::find(out.begin(), out.end(), b) == out.end()) out.push_back(b);
  };
  if (family(key) == "modbus") add({9600, 19200, 4800, 38400, 115200, 2400});
  else if ((family(key) == "pylontech" || key == "dyness") && info->port != Port::kCan) add({115200, 9600});
  else if (key == "jk") add({115200, 9600});
  else if (key == "ant") add({19200, 9600});
  return out;
}

// Whether a reader admits a port and a speed.
inline bool admits_port(std::string_view key, Port port) {
  const std::vector<Port> list = ports(key);
  return std::find(list.begin(), list.end(), port) != list.end();
}
inline bool admits_speed(std::string_view key, int baud) {
  const std::vector<int> list = speeds(key);
  return std::find(list.begin(), list.end(), baud) != list.end();
}

// The adapter board is needed for every port but the RS485 of the board.
inline bool needs_adapter(Port port) { return port != Port::kRs485; }

// Where a port is: the connector and the pins (the adapter board is on the JP1 header of the screen). Names of pins only, so no translation is needed.
inline const char* wiring(Port port) {
  switch (port) {
    case Port::kRs485: return "RS485: J4, GPIO26 / GPIO27";
    case Port::kRs232: return "RS232 (MAX3232): JP1, TX GPIO2, RX GPIO3";
    case Port::kTtl: return "TTL UART: JP1, TX GPIO4, RX GPIO5";
    case Port::kCan: return "CAN (TJA1057): JP1, TX GPIO32, RX GPIO33, 120 ohm";
  }
  return "";
}

// The usual choice of a model; of one of its protocols.
inline void set_protocol(Choice& c, const char* key) {
  c.protocol = protocol(key)->key;
  c.port = protocol(key)->port;
  c.baud = protocol(key)->baud;
}
inline Choice usual(std::size_t equipment) {
  Choice c;
  c.equipment = equipment < kEquipmentCount ? equipment : 0;
  set_protocol(c, kEquipment[c.equipment].protocol);
  return c;
}

// What is kept: make|model|protocol|port|speed, as words (so that a catalogue that grows does not move the choice).
inline std::string serialize(const Choice& c) {
  return std::string(kEquipment[c.equipment].brand) + "|" + kEquipment[c.equipment].model + "|" + c.protocol + "|" + port_key(c.port) + "|" + std::to_string(c.baud);
}

// The kept choice of a kind. What no longer exists or is not admitted goes back to the usual value; a text that names no model gives the first of the kind.
inline Choice parse(Kind kind, std::string_view text) {
  std::string_view part[5];
  for (std::size_t n = 0; n < 5; ++n) {
    const std::size_t bar = text.find('|');
    part[n] = text.substr(0, bar);
    text = bar == std::string_view::npos ? std::string_view() : text.substr(bar + 1);
  }
  std::size_t found = equipment_index(kind, 0);
  for (std::size_t i = 0; i < kEquipmentCount; ++i)
    if (kind_of(i) == kind && part[0] == kEquipment[i].brand && part[1] == kEquipment[i].model) { found = i; break; }
  Choice c = usual(found);
  if (part[0] != kEquipment[found].brand || part[1] != kEquipment[found].model) return c;
  for (const char* key : protocols(found))
    if (part[2] == key) set_protocol(c, key);
  if (part[2] != c.protocol) return c;
  for (const Port port : ports(c.protocol))
    if (part[3] == port_key(port)) c.port = port;
  for (const int baud : speeds(c.protocol))
    if (part[4] == std::to_string(baud)) c.baud = baud;
  return c;
}

}  // namespace armor::solarhmi::tester::choice
