// ARMOR-NODE-SOLAR-HMI - a simulated port with simulated batteries and inverters at the end of it, for the tests and the screen simulator of the checker.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// SimLine is a `tester::Line` that answers what is written to it as the document of each protocol says, from a scenario (a battery that is good, one with a cell out, one with a fault
// word ...), and can have the faults of a real line switched on: silence, noise before the reply, a bit flipped in the checksum, a reply cut short, bytes handed over a few at a time.
// NOTHING here has run on a real unit: the answers are made from the public documents of each protocol (and, for the Pylontech console, from captures of real consoles kept in
// tests/pylontech_*_real.hpp).
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <initializer_list>
#include <map>
#include <utility>
#include <string>
#include <vector>

#include "pylontech.hpp"
#include "tester_session.hpp"
#include "voltronic.hpp"

namespace armor::solarhmi::tester::sim {

using Bytes = std::vector<std::uint8_t>;
using Responder = std::function<Bytes(const Bytes&)>;

class SimLine final : public Line {
 public:
  Responder responder;
  bool port_ok = true;        // false: open() fails (the board has no such port)
  bool silent = false;        // never answers
  bool flip_checksum = false; // the last byte of each answer has a bit flipped (the check of the frame fails)
  bool cut_short = false;     // the answer loses its last third
  bool noise_first = false;   // some bytes of noise come before each answer
  std::size_t chunk = 0;      // 0: all at once; n: n bytes per read
  Bytes stream;               // bytes that arrive by themselves when the port is opened (VE.Direct)
  std::deque<CanFrame> can;   // frames heard on the bus
  std::vector<Bytes> sent;    // everything that was written
  Port opened = Port::kRs485;
  int baud = 0;
  bool is_open = false;
  int opens = 0;

  bool open(Port port, int rate) override {
    if (!port_ok) return false;
    opened = port; baud = rate; is_open = true; ++opens;
    rx_.insert(rx_.end(), stream.begin(), stream.end());
    return true;
  }
  void close() override { is_open = false; }
  bool write(const std::uint8_t* data, std::size_t length) override {
    sent.emplace_back(data, data + length);
    if (silent || !responder) return true;
    Bytes reply = responder(sent.back());
    if (cut_short && reply.size() > 3) reply.resize(reply.size() * 2 / 3);
    if (flip_checksum && !reply.empty()) reply[reply.size() > 3 ? reply.size() - 2 : 0] ^= 0x04;
    if (noise_first) rx_.insert(rx_.end(), {0x00, 0xFF, 0x13, 0x7E});
    rx_.insert(rx_.end(), reply.begin(), reply.end());
    return true;
  }
  std::size_t read(std::uint8_t* out, std::size_t max) override {
    std::size_t n = std::min(max, rx_.size());
    if (chunk != 0) n = std::min(n, chunk);
    for (std::size_t i = 0; i < n; ++i) { out[i] = rx_.front(); rx_.pop_front(); }
    return n;
  }
  bool read_can(CanFrame& f) override {
    if (can.empty()) return false;
    f = can.front();
    can.pop_front();
    return true;
  }
  void flush() override {
    rx_.clear();
    if (is_open) rx_.insert(rx_.end(), stream.begin(), stream.end());   // a unit that talks by itself goes on talking
  }

 private:
  std::deque<std::uint8_t> rx_;
};

// ---- what a unit is, in each scenario -----------------------------------------------------------------------------------------------------------------

struct Pack {
  std::vector<int> cells_mv = std::vector<int>(16, 3300);
  std::vector<double> temps_c = {23.0, 24.0, 25.0, 24.0};
  double current_a = -5.0;     // positive: charging
  int soc = 76;
  int cycles = 412;
  double remaining_ah = 76.0, full_ah = 100.0;
  bool charge_mos = true, discharge_mos = true;
  Bytes daly_fault{0, 0, 0, 0, 0, 0, 0};   // the seven bytes of 0x98
  unsigned jbd_protection = 0;
  unsigned jk_warning = 0;
  double voltage_v() const { int s = 0; for (int c : cells_mv) s += c; return s / 1000.0; }
};

inline Pack good_pack() { return Pack(); }
inline Pack unbalanced_pack() { Pack p; p.cells_mv[5] = 3050; p.cells_mv[9] = 3420; return p; }
inline Pack worn_pack() { Pack p; p.cycles = 6400; p.full_ah = 62.0; p.remaining_ah = 40.0; p.soc = 40; return p; }
inline Pack hot_pack() { Pack p; p.temps_c = {52.0, 58.0, 49.0, 50.0}; return p; }

namespace detail {
inline void put16(Bytes& b, unsigned v) { b.push_back(static_cast<std::uint8_t>(v >> 8)); b.push_back(static_cast<std::uint8_t>(v)); }
inline void put32(Bytes& b, unsigned long v) { put16(b, static_cast<unsigned>(v >> 16)); put16(b, static_cast<unsigned>(v & 0xFFFF)); }
inline Bytes text(const std::string& s) { return Bytes(s.begin(), s.end()); }
}  // namespace detail

// ---- Daly ---------------------------------------------------------------------------------------------------------------------------------------------

inline Bytes daly_frame(std::uint8_t id, const Bytes& d8) {
  Bytes f{0xA5, 0x01, id, 0x08};
  f.insert(f.end(), d8.begin(), d8.end());
  f.resize(12, 0);
  unsigned sum = 0;
  for (std::uint8_t b : f) sum += b;
  f.push_back(static_cast<std::uint8_t>(sum));
  return f;
}

inline Responder daly(const Pack& p) {
  return [p](const Bytes& request) {
    Bytes out;
    if (request.size() != 13) return out;
    const std::uint8_t id = request[2];
    Bytes d;
    using detail::put16;
    if (id == 0x90) { put16(d, static_cast<unsigned>(p.voltage_v() * 10)); put16(d, 0); put16(d, static_cast<unsigned>(30000 + p.current_a * 10)); put16(d, static_cast<unsigned>(p.soc * 10)); }
    else if (id == 0x93) { d = {static_cast<std::uint8_t>(p.current_a > 0.5 ? 1 : p.current_a < -0.5 ? 2 : 0), p.charge_mos, p.discharge_mos, 1}; detail::put32(d, static_cast<unsigned long>(p.remaining_ah * 1000)); }
    else if (id == 0x94) { d = {static_cast<std::uint8_t>(p.cells_mv.size()), static_cast<std::uint8_t>(p.temps_c.size()), 0, 0, 0}; put16(d, static_cast<unsigned>(p.cycles)); }
    else if (id == 0x95) {
      for (std::size_t first = 0, frame = 1; first < p.cells_mv.size(); first += 3, ++frame) {
        Bytes f{static_cast<std::uint8_t>(frame)};
        for (std::size_t i = 0; i < 3; ++i) put16(f, first + i < p.cells_mv.size() ? static_cast<unsigned>(p.cells_mv[first + i]) : 0);
        const Bytes one = daly_frame(0x95, f);
        out.insert(out.end(), one.begin(), one.end());
      }
      return out;
    } else if (id == 0x96) {
      for (std::size_t first = 0, frame = 1; first < p.temps_c.size(); first += 7, ++frame) {
        Bytes f{static_cast<std::uint8_t>(frame)};
        for (std::size_t i = 0; i < 7; ++i) f.push_back(static_cast<std::uint8_t>(first + i < p.temps_c.size() ? p.temps_c[first + i] + 40 : 0));
        const Bytes one = daly_frame(0x96, f);
        out.insert(out.end(), one.begin(), one.end());
      }
      return out;
    } else if (id == 0x97) d = Bytes(6, 0);
    else if (id == 0x98) d = p.daly_fault;
    else return out;
    return daly_frame(id, d);
  };
}

// ---- JBD ----------------------------------------------------------------------------------------------------------------------------------------------

inline Bytes jbd_frame(std::uint8_t command, const Bytes& data) {
  Bytes f{0xDD, command, 0x00, static_cast<std::uint8_t>(data.size())};
  f.insert(f.end(), data.begin(), data.end());
  unsigned sum = 0;
  for (std::size_t i = 2; i < f.size(); ++i) sum += f[i];
  detail::put16(f, static_cast<std::uint16_t>(0x10000u - sum));
  f.push_back(0x77);
  return f;
}

inline Responder jbd(const Pack& p) {
  return [p](const Bytes& request) {
    Bytes d;
    using detail::put16;
    if (request.size() != 7) return d;
    if (request[2] == 0x03) {
      put16(d, static_cast<unsigned>(p.voltage_v() * 100));
      put16(d, static_cast<unsigned>(static_cast<int>(p.current_a * 100) & 0xFFFF));
      put16(d, static_cast<unsigned>(p.remaining_ah * 100)); put16(d, static_cast<unsigned>(p.full_ah * 100)); put16(d, static_cast<unsigned>(p.cycles));
      put16(d, 0); put16(d, 0); put16(d, 0);                  // date, balance low, balance high
      put16(d, p.jbd_protection);
      d.push_back(0x20); d.push_back(static_cast<std::uint8_t>(p.soc)); d.push_back(0x03); d.push_back(static_cast<std::uint8_t>(p.cells_mv.size())); d.push_back(static_cast<std::uint8_t>(p.temps_c.size()));
      for (double t : p.temps_c) put16(d, static_cast<unsigned>(t * 10 + 2731));
      return jbd_frame(0x03, d);
    }
    if (request[2] == 0x04) { for (int mv : p.cells_mv) put16(d, static_cast<unsigned>(mv)); return jbd_frame(0x04, d); }
    if (request[2] == 0x05) return jbd_frame(0x05, detail::text("JBD-SP04S"));
    return d;
  };
}

// ---- JK -----------------------------------------------------------------------------------------------------------------------------------------------

inline Responder jk(const Pack& p) {
  return [p](const Bytes& request) {
    Bytes f;
    if (request.size() != 21 || request[0] != 0x4E) return f;
    using detail::put16;
    Bytes data;
    data.push_back(0x79);
    data.push_back(static_cast<std::uint8_t>(p.cells_mv.size() * 3));
    for (std::size_t i = 0; i < p.cells_mv.size(); ++i) { data.push_back(static_cast<std::uint8_t>(i + 1)); put16(data, static_cast<unsigned>(p.cells_mv[i])); }
    const auto temp = [](double t) { return static_cast<unsigned>(t >= 0 ? t : 100 - t); };
    data.push_back(0x80); put16(data, temp(p.temps_c.empty() ? 25 : p.temps_c[0]));
    data.push_back(0x81); put16(data, temp(p.temps_c.size() > 1 ? p.temps_c[1] : 25));
    data.push_back(0x82); put16(data, temp(p.temps_c.size() > 2 ? p.temps_c[2] : 25));
    data.push_back(0x83); put16(data, static_cast<unsigned>(p.voltage_v() * 100));
    data.push_back(0x84); put16(data, static_cast<unsigned>(10000 - p.current_a * 100));
    data.push_back(0x85); data.push_back(static_cast<std::uint8_t>(p.soc));
    data.push_back(0x87); put16(data, static_cast<unsigned>(p.cycles));
    data.push_back(0x8A); put16(data, static_cast<unsigned>(p.cells_mv.size()));
    data.push_back(0x8B); put16(data, p.jk_warning);
    data.push_back(0xAA); detail::put32(data, static_cast<unsigned long>(p.full_ah));
    data.push_back(0xC0); data.push_back(0);
    // 4E 57, length, terminal (4), command, source, type (reply), data, record (4), 0x68, checksum (4)
    f = {0x4E, 0x57, 0, 0, 0, 0, 0, 0, 0x06, 0x00, 0x01};
    f.insert(f.end(), data.begin(), data.end());
    f.insert(f.end(), {0, 0, 0, 1, 0x68});
    const std::size_t whole = f.size() + 4;
    f[2] = static_cast<std::uint8_t>((whole - 2) >> 8);
    f[3] = static_cast<std::uint8_t>(whole - 2);
    unsigned sum = 0;
    for (std::uint8_t b : f) sum += b;
    f.insert(f.end(), {0, 0, static_cast<std::uint8_t>(sum >> 8), static_cast<std::uint8_t>(sum)});
    return f;
  };
}

// ---- the console of a Pylontech battery, answering from texts (real captures in the tests) ------------------------------------------------------------

inline Responder console(const std::map<std::string, std::string>& answers) {
  return [answers](const Bytes& request) {
    std::string line(request.begin(), request.end());
    while (!line.empty() && (line.front() == '\r' || line.front() == '\n')) line.erase(line.begin());
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
    const auto it = answers.find(line);
    if (it != answers.end()) return detail::text(it->second);
    return detail::text("@\r\nCommand not found\r\n$$\r\n\r\npylon>\r\n");
  };
}

// ---- Pylontech over RS485 ---------------------------------------------------------------------------------------------------------------------------

inline std::string hex(unsigned long v, int digits) { return pylontech::hex(static_cast<unsigned>(v), digits); }

inline Responder pylontech_rs485(const Pack& p, int modules = 1) {
  return [p, modules](const Bytes& request) {
    const std::string text(request.begin(), request.end());
    pylontech::Frame frame;
    if (!pylontech::parse_frame(text, frame)) return Bytes();
    std::string info;
    if (frame.cid2 == 0x42) {
      info = "00" + hex(static_cast<unsigned long>(modules), 2);
      for (int m = 0; m < modules; ++m) {
        info += hex(p.cells_mv.size(), 2);
        for (int mv : p.cells_mv) info += hex(static_cast<unsigned long>(mv) & 0xFFFF, 4);
        info += hex(p.temps_c.size(), 2);
        for (double t : p.temps_c) info += hex(static_cast<unsigned long>(t * 10 + 2731), 4);
        info += hex(static_cast<unsigned long>(static_cast<int>(p.current_a * 10)) & 0xFFFF, 4);
        info += hex(static_cast<unsigned long>(p.voltage_v() * 1000), 4);
        // a pack of more than 65 Ah says its capacities again in three bytes (the "items" figure is then above 2)
        const bool large = p.full_ah * 1000 > 65535;
        info += hex(static_cast<unsigned long>(large ? 65535 : p.remaining_ah * 1000), 4) + (large ? "03" : "02") + hex(static_cast<unsigned long>(large ? 65535 : p.full_ah * 1000), 4) + hex(static_cast<unsigned long>(p.cycles), 4);
        if (large) info += hex(static_cast<unsigned long>(p.remaining_ah * 1000), 6) + hex(static_cast<unsigned long>(p.full_ah * 1000), 6);
      }
    } else if (frame.cid2 == 0x44) {
      // data flag, command value, 15 or 16 cells all normal, 5 temperatures, three currents/voltage, five status bytes (both switches on)
      info = "0002" + hex(p.cells_mv.size(), 2) + std::string(p.cells_mv.size() * 2, '0') + "05" + std::string(10, '0') + "000000" + "00" + hex(0x06, 2) + "000000";
    } else if (frame.cid2 == 0x92) {
      info = "02" + hex(5400, 4) + hex(4500, 4) + hex(1000, 4) + hex(static_cast<unsigned long>(-1000) & 0xFFFF, 4) + "C0";
    } else {
      return Bytes();
    }
    const std::string reply = pylontech::build_frame(0x20, 2, 0x46, 0x00, info);
    return Bytes(reply.begin(), reply.end());
  };
}

// ---- the battery pack system of Pylontech: 0x61 and 0x62, to the host address (0x12 in the examples of the public guide) -------------------------------------------------

// `alarm_bytes` is the INFO of the answer to 0x62 as one number: system alarm status 1 and 2, system protection status 1 and 2, the first one in the high byte.
inline Responder pylontech_system(const Pack& p, unsigned long alarm_bytes = 0, unsigned address = 0x12) {
  return [p, alarm_bytes, address](const Bytes& request) {
    const std::string text(request.begin(), request.end());
    pylontech::Frame frame;
    if (!pylontech::parse_frame(text, frame) || frame.address != address) return Bytes();
    std::string info;
    if (frame.cid2 == 0x61) {
      int low = 99999, high = 0;
      for (int mv : p.cells_mv) { low = std::min(low, mv); high = std::max(high, mv); }
      double tmin = 99, tmax = -99, tsum = 0;
      for (double t : p.temps_c) { tmin = std::min(tmin, t); tmax = std::max(tmax, t); tsum += t; }
      const auto kelvin = [](double c) { return hex(static_cast<unsigned long>(c * 10 + 2731), 4); };
      info = hex(static_cast<unsigned long>(p.voltage_v() * 1000), 4) + hex(static_cast<unsigned long>(static_cast<int>(p.current_a * 100)) & 0xFFFF, 4) + hex(static_cast<unsigned long>(p.soc), 2);
      info += hex(static_cast<unsigned long>(p.cycles), 4) + hex(static_cast<unsigned long>(p.cycles + 40), 4) + hex(97, 2) + hex(96, 2);
      info += hex(static_cast<unsigned long>(high), 4) + "0304" + hex(static_cast<unsigned long>(low), 4) + "0104";
      info += kelvin(tsum / static_cast<double>(p.temps_c.size())) + kelvin(tmax) + "0305" + kelvin(tmin) + "0105";
      info += kelvin(30) + kelvin(32) + "0306" + kelvin(28) + "0106" + kelvin(26) + kelvin(27) + "0307" + kelvin(25) + "0107";
    } else if (frame.cid2 == 0x62) {
      info = hex(alarm_bytes, 8);
    } else {
      return Bytes();
    }
    const std::string reply = pylontech::build_frame(0x20, address, 0x46, 0x00, info);
    return Bytes(reply.begin(), reply.end());
  };
}

// ---- Voltronic PI30 ---------------------------------------------------------------------------------------------------------------------------------

struct VoltronicUnit {
  std::string qpigs = "000.0 00.0 230.0 50.0 0161 0119 003 460 57.50 012 100 0069 0014 103.8 57.45 00000 00110110 00 00 00856 010";
  std::string qmod = "B";
  std::string qpiws = "000000000000000000000000000000000000";
};

inline Bytes voltronic_reply(const std::string& text) {
  Bytes b{'('};
  b.insert(b.end(), text.begin(), text.end());
  const std::array<std::uint8_t, 2> crc = voltronic::wire_crc(b.data(), b.size());
  b.push_back(crc[0]);
  b.push_back(crc[1]);
  b.push_back('\r');
  return b;
}

inline Responder voltronic_pi30(const VoltronicUnit& u) {
  return [u](const Bytes& request) {
    const std::string command(request.begin(), request.end() - (request.size() >= 3 ? 3 : 0));
    if (command == "QPIGS") return voltronic_reply(u.qpigs);
    if (command == "QMOD") return voltronic_reply(u.qmod);
    if (command == "QPIWS") return voltronic_reply(u.qpiws);
    return voltronic_reply("NAK");
  };
}

// ---- Modbus -------------------------------------------------------------------------------------------------------------------------------------------

// A Modbus unit with registers; answers function 0x03 and 0x04 reads and refuses a register it does not have.
inline Responder modbus(const std::map<std::uint16_t, std::uint16_t>& registers, std::uint8_t address = 1) {
  return [registers, address](const Bytes& request) {
    Bytes out;
    if (request.size() != 8 || request[0] != address) return out;
    const unsigned first = static_cast<unsigned>((request[2] << 8) | request[3]), count = static_cast<unsigned>((request[4] << 8) | request[5]);
    out = {address, request[1], static_cast<std::uint8_t>(count * 2)};
    for (unsigned r = 0; r < count; ++r) {
      const auto it = registers.find(static_cast<std::uint16_t>(first + r));
      if (it == registers.end()) { out = {address, static_cast<std::uint8_t>(request[1] | 0x80), 0x02}; break; }
      detail::put16(out, it->second);
    }
    const std::uint16_t crc = drivers::crc16_modbus(out.data(), out.size());
    out.push_back(static_cast<std::uint8_t>(crc));
    out.push_back(static_cast<std::uint8_t>(crc >> 8));
    return out;
  };
}

// ---- VE.Direct text block ------------------------------------------------------------------------------------------------------------------------

inline Bytes vedirect_block(const std::vector<std::pair<std::string, std::string>>& fields) {
  Bytes b;
  const auto add = [&b](const std::string& s) { b.insert(b.end(), s.begin(), s.end()); };
  for (const auto& f : fields) add("\r\n" + f.first + "\t" + f.second);
  add("\r\nChecksum\t");
  unsigned sum = 0;
  for (std::uint8_t c : b) sum += c;
  b.push_back(static_cast<std::uint8_t>((256 - (sum & 0xFF)) & 0xFF));
  return b;
}

// ---- Pylontech CAN ----------------------------------------------------------------------------------------------------------------------------------

inline std::deque<CanFrame> pylontech_can(double volts, double amps, int soc, int soh, double temp_c, unsigned protection = 0, unsigned alarm = 0) {
  std::deque<CanFrame> frames;
  const auto frame = [&](std::uint32_t id, std::initializer_list<int> bytes) {
    CanFrame f;
    f.id = id;
    f.length = static_cast<std::uint8_t>(bytes.size());
    std::size_t i = 0;
    for (int b : bytes) f.data[i++] = static_cast<std::uint8_t>(b);
    frames.push_back(f);
  };
  const auto lo = [](long v) { return static_cast<int>(v & 0xFF); };
  const auto hi = [](long v) { return static_cast<int>((v >> 8) & 0xFF); };
  frame(0x351, {lo(540), hi(540), lo(500), hi(500), lo(500), hi(500), lo(440), hi(440)});
  frame(0x355, {soc, 0, soh, 0});
  frame(0x356, {lo(static_cast<long>(volts * 100)), hi(static_cast<long>(volts * 100)), lo(static_cast<long>(amps * 10)), hi(static_cast<long>(amps * 10)), lo(static_cast<long>(temp_c * 10)), hi(static_cast<long>(temp_c * 10))});
  frame(0x359, {static_cast<int>(protection & 0xFF), static_cast<int>((protection >> 8) & 0xFF), static_cast<int>(alarm & 0xFF), static_cast<int>((alarm >> 8) & 0xFF), 1, 'P', 'N'});
  frame(0x35C, {0xC0, 0});
  frame(0x35E, {'P', 'Y', 'L', 'O', 'N', ' ', ' ', ' '});
  return frames;
}

}  // namespace armor::solarhmi::tester::sim
