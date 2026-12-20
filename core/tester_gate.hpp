// ARMOR-NODE-SOLAR-HMI - the battery and inverter checker: the closed lists of what it may send, per protocol. Everything that goes out of a port passes this gate first.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// READ ONLY, strictly. A request is let through only when it is exactly one of the reading requests of its protocol; a command that writes, controls, resets, logs in ("login debug"
// of a Pylontech console included) or is not on the list is refused, and the session stops. CAN and VE.Direct send nothing at all.
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "ant_bms.hpp"
#include "driver_modbus.hpp"
#include "tester_model.hpp"
#include "voltronic_pi18.hpp"

namespace armor::solarhmi::tester::gate {

constexpr std::size_t kMostRequestBytes = 64;

namespace detail {
inline bool digits(std::string_view s, std::size_t most_digits, long& out) {
  if (s.empty() || s.size() > most_digits) return false;
  long n = 0;
  for (char c : s) { if (c < '0' || c > '9') return false; n = n * 10 + (c - '0'); }
  out = n;
  return true;
}

// The console commands that read: `pwr`, `pwr <n>`, `pwrsys`, `bat <n>`, `info <n>`, `stat <n>`, `soh <n>`, `data event <n>`. One command per request, ended by CR; a bare CR may come first
// (it wakes the console). Nothing else: not `login`, not `config`, not `ctrl`, not `shut`, not `reset`, not `debug`.
inline bool console(const std::uint8_t* data, std::size_t n) {
  std::size_t start = 0;
  while (start < n && data[start] == '\r') ++start;
  if (n - start < 4 || data[n - 1] != '\r') return false;
  const std::string line(reinterpret_cast<const char*>(data) + start, n - start - 1);
  for (char c : line) if (c < 0x20 || c > 0x7E) return false;
  if (line == "pwr" || line == "pwrsys") return true;
  const std::size_t space = line.find(' ');
  if (space == std::string::npos) return false;
  const std::string name = line.substr(0, space);
  std::string argument = line.substr(space + 1);
  long n_value = 0;
  if (name == "data") {
    if (argument.rfind("event ", 0) != 0) return false;
    return digits(std::string_view(argument).substr(6), 6, n_value) && n_value >= 1;
  }
  if (name != "pwr" && name != "bat" && name != "info" && name != "stat" && name != "soh") return false;
  return digits(argument, 2, n_value) && n_value >= 1 && n_value <= 16;
}

inline bool pylontech_rs485(const std::uint8_t* data, std::size_t n, int address, bool values_and_parameters_only) {
  if (n < 18 || data[0] != '~' || data[n - 1] != '\r') return false;
  pylontech::Frame frame;
  if (!pylontech::parse_frame(std::string_view(reinterpret_cast<const char*>(data), n), frame)) return false;
  if (frame.cid1 != 0x46) return false;
  if (address >= 0 && frame.address != static_cast<unsigned>(address)) return false;   // only the battery the person chose
  // a Dyness B4850 or B3 knows only the values (0x42) and the system parameters (0x47)
  if (values_and_parameters_only) return frame.cid2 == 0x42 || frame.cid2 == 0x47;
  for (unsigned cid2 : {0x42u, 0x44u, 0x47u, 0x4Fu, 0x51u, 0x92u, 0x93u}) if (frame.cid2 == cid2) return true;   // analogue, alarms, parameters, version, device, limits, serial: reads
  return false;
}

// The two reading commands of the battery pack system (only for the host address): the analogue values of the whole system (0x61) and its alarm and protection status (0x62).
inline bool pylontech_system(const std::uint8_t* data, std::size_t n) {
  if (n < 18 || data[0] != '~' || data[n - 1] != '\r') return false;
  pylontech::Frame frame;
  if (!pylontech::parse_frame(std::string_view(reinterpret_cast<const char*>(data), n), frame)) return false;
  return frame.cid1 == 0x46 && (frame.cid2 == 0x61 || frame.cid2 == 0x62) && frame.info.empty();
}

inline bool daly(const std::uint8_t* data, std::size_t n) {
  if (n != 13 || data[0] != 0xA5 || data[1] != 0x40 || data[3] != 0x08) return false;
  if (data[2] < 0x90 || data[2] > 0x98) return false;   // 0x90..0x98 read; the writing ones are 0xD9 and above
  unsigned sum = 0;
  for (std::size_t i = 0; i < 12; ++i) { if (i >= 4 && data[i] != 0) return false; sum += data[i]; }
  return static_cast<std::uint8_t>(sum) == data[12];
}

inline bool jbd(const std::uint8_t* data, std::size_t n) {
  if (n != 7 || data[0] != 0xDD || data[1] != 0xA5 || data[3] != 0x00 || data[6] != 0x77) return false;   // 0xA5 reads, 0x5A writes
  if (data[2] != 0x03 && data[2] != 0x04 && data[2] != 0x05) return false;
  const std::uint16_t sum = static_cast<std::uint16_t>(0x10000u - data[2]);
  return data[4] == static_cast<std::uint8_t>(sum >> 8) && data[5] == static_cast<std::uint8_t>(sum);
}

inline bool jk(const std::uint8_t* data, std::size_t n) {
  const std::vector<std::uint8_t> read_all = drivers::JkDriver::request();
  return n == read_all.size() && std::equal(read_all.begin(), read_all.end(), data);
}

inline bool modbus(const std::uint8_t* data, std::size_t n, int address) {
  if (n != 8 || (data[1] != 0x03 && data[1] != 0x04)) return false;
  if (address >= 0 && data[0] != static_cast<std::uint8_t>(address)) return false;   // only the unit the person chose   // 0x03 and 0x04 read registers; 0x05, 0x06, 0x0F, 0x10 and the rest write
  const unsigned count = static_cast<unsigned>((data[4] << 8) | data[5]);
  if (count < 1 || count > 64) return false;
  const std::uint16_t crc = drivers::crc16_modbus(data, 6);
  return data[6] == static_cast<std::uint8_t>(crc) && data[7] == static_cast<std::uint8_t>(crc >> 8);
}

inline bool pi30(const std::uint8_t* data, std::size_t n) {
  if (n < 6 || data[n - 1] != '\r') return false;
  const std::size_t text = n - 3;
  const std::array<std::uint8_t, 2> crc = voltronic::wire_crc(data, text);
  if (data[text] != crc[0] || data[text + 1] != crc[1]) return false;
  const std::string_view command(reinterpret_cast<const char*>(data), text);
  for (const char* known : {"QPIGS", "QMOD", "QPIWS", "QPIRI", "QID", "QVFW", "QPIGS2", "QPGS0", "QPGS1", "QPGS2", "QET", "QT"}) if (command == known) return true;
  return false;
}

// PI00 asks the same reading words with no CRC: only these three.
inline bool pi00(const std::uint8_t* data, std::size_t n) {
  if (n < 5 || data[n - 1] != 0x0D) return false;
  const std::string_view command(reinterpret_cast<const char*>(data), n - 1);
  return command == "QPIGS" || command == "QMOD" || command == "QPIWS";
}

// The two "send me your readings" requests of an ANT-BMS, and nothing else.
inline bool ant(const std::uint8_t* data, std::size_t n) {
  for (const auto protocol : {::armor::solar::ant::Protocol::kOld, ::armor::solar::ant::Protocol::kNew}) {
    const std::vector<std::uint8_t> read = ::armor::solar::ant::request(protocol);
    if (read.size() == n && std::equal(read.begin(), read.end(), data)) return true;
  }
  return false;
}

inline bool pi18(const std::uint8_t* data, std::size_t n) {
  if (n < 9 || data[0] != '^' || data[1] != 'P' || data[n - 1] != '\r') return false;
  const std::string_view command(reinterpret_cast<const char*>(data) + 5, n - 8);
  std::vector<std::uint8_t> expected;
  return voltronic::pi18::build_command(command, expected) && expected.size() == n && std::equal(expected.begin(), expected.end(), data);
}
// PI17 asks with no CRC: the status, the powers, the mode and the warnings, and nothing else.
inline bool pi17(const std::uint8_t* data, std::size_t n) {
  for (const char* command : {"GS", "PS", "MOD", "WS"}) {
    std::vector<std::uint8_t> expected;
    if (voltronic::pi17::build_command(command, expected) && expected.size() == n && std::equal(expected.begin(), expected.end(), data)) return true;
  }
  return false;
}
}  // namespace detail

// Whether `n` bytes may be sent on a port that speaks `protocol_key`. `why` (optional) says what is wrong. `address` (Pylontech RS485, Dyness, Modbus): the only one that may be
// asked; -1 does not hold the request to one address.
inline bool allowed(std::string_view protocol_key, const std::uint8_t* data, std::size_t n, std::string* why = nullptr, int address = -1) {
  const auto no = [&](const char* reason) { if (why) *why = reason; return false; };
  if (n == 0) return true;
  if (n > kMostRequestBytes) return no("too_long");
  const ProtocolInfo* info = protocol(protocol_key);
  if (info == nullptr) return no("unknown_protocol");
  if (protocol_key == "pylontech-console") return detail::console(data, n) ? true : no("not_a_reading_command");
  if (protocol_key == "pylontech-rs485") return detail::pylontech_rs485(data, n, address, false) ? true : no("not_a_reading_command");
  if (protocol_key == "dyness") return detail::pylontech_rs485(data, n, address, true) ? true : no("not_a_reading_command");
  if (protocol_key == "pylontech-system") return detail::pylontech_system(data, n) ? true : no("not_a_reading_command");
  if (protocol_key == "daly" || protocol_key == "daly-rs485") return detail::daly(data, n) ? true : no("not_a_reading_command");
  if (protocol_key == "jbd") return detail::jbd(data, n) ? true : no("not_a_reading_command");
  if (protocol_key == "jk") return detail::jk(data, n) ? true : no("not_a_reading_command");
  if (protocol_key == "ant") return detail::ant(data, n) ? true : no("not_a_reading_command");
  if (protocol_key == "voltronic-pi00") return detail::pi00(data, n) ? true : no("not_a_reading_command");
  if (protocol_key == "voltronic-pi41" || protocol_key == "voltronic-pi34" || protocol_key == "voltronic-revo") return detail::pi30(data, n) ? true : no("not_a_reading_command");
  if (protocol_key == "voltronic-pi17") return detail::pi17(data, n) ? true : no("not_a_reading_command");
  if (protocol_key == "voltronic-pi30" || protocol_key == "voltronic-pi30max") return detail::pi30(data, n) ? true : no("not_a_reading_command");
  if (protocol_key == "voltronic-pi18") return detail::pi18(data, n) ? true : no("not_a_reading_command");
  if (protocol_key.rfind("modbus-", 0) == 0) return detail::modbus(data, n, address) ? true : no("not_a_reading_command");
  return no("this_protocol_sends_nothing");   // CAN and VE.Direct are only listened to
}

}  // namespace armor::solarhmi::tester::gate
