// ARMOR-NODE-SOLAR-HMI host tests - small helpers to feed a protocol driver the bytes of a frame the way the poller does.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "../core/driver_modbus.hpp"

namespace feed {

using armor::solar::drivers::Driver;
using armor::solar::drivers::Rx;

// The result of the last byte of a frame (the first result that is not "more" ends the feed), with the next question the driver asked.
struct Heard {
  Rx rx = Rx::kMore;
  std::vector<std::uint8_t> next;
};

inline Heard bytes(Driver& driver, const std::vector<std::uint8_t>& frame) {
  Heard heard;
  for (const std::uint8_t b : frame) {
    heard.next.clear();
    heard.rx = driver.feed(b, heard.next);
    if (heard.rx != Rx::kMore) break;
  }
  return heard;
}

inline Heard text(Driver& driver, const std::string& frame) { return bytes(driver, std::vector<std::uint8_t>(frame.begin(), frame.end())); }

inline Heard silence(Driver& driver) {
  Heard heard;
  heard.rx = driver.timeout(heard.next);
  return heard;
}

// A Modbus reply to a read of registers: [address, 03, byte count, registers (big endian), CRC low, CRC high].
inline std::vector<std::uint8_t> modbus_reply(std::uint8_t address, const std::vector<std::uint16_t>& registers) {
  std::vector<std::uint8_t> out{address, 0x03, static_cast<std::uint8_t>(registers.size() * 2)};
  for (const std::uint16_t r : registers) {
    out.push_back(static_cast<std::uint8_t>(r >> 8));
    out.push_back(static_cast<std::uint8_t>(r));
  }
  const std::uint16_t crc = armor::solar::drivers::crc16_modbus(out.data(), out.size());
  out.push_back(static_cast<std::uint8_t>(crc));
  out.push_back(static_cast<std::uint8_t>(crc >> 8));
  return out;
}

inline bool near(double a, double b, double tolerance = 0.001) { return std::fabs(a - b) <= tolerance; }

}  // namespace feed
