// ARMOR-NODE-SOLAR-HMI host tests - the Modbus RTU driver: the CRC, the three register maps, the questions it asks one after the other, the layout guard of the SMG II family, the
// frames that are spoiled (CRC, refusal, wrong length, noise, silence) and a fuzz run with a fixed seed.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "driver_feed.hpp"

using namespace armor::solar::drivers;
using feed::near;

static std::vector<std::uint8_t> refusal(std::uint8_t address, std::uint8_t code) {
  std::vector<std::uint8_t> out{address, 0x83, code};
  const std::uint16_t crc = crc16_modbus(out.data(), out.size());
  out.push_back(static_cast<std::uint8_t>(crc));
  out.push_back(static_cast<std::uint8_t>(crc >> 8));
  return out;
}

static bool has(const Out& out, const char* warning) {
  for (const std::string& w : out.warnings) if (w == warning) return true;
  return false;
}

// The main block of the SMG II (registers 201..234) with the figures of a unit that runs on its battery with the panels working.
static std::vector<std::uint16_t> smg2_main() {
  std::vector<std::uint16_t> r(34, 0);
  const auto set = [&r](int reg, int value) { r[static_cast<std::size_t>(reg - 201)] = static_cast<std::uint16_t>(value); };
  set(201, 3); set(202, 2300); set(203, 5000); set(210, 2301); set(212, 5000); set(213, 800); set(214, 900); set(215, 520);
  set(219, 3000); set(220, 50); set(223, 1500); set(224, 1); set(225, 40); set(226, 45); set(227, 50); set(229, 87); set(232, 100); set(233, 1);
  return r;
}

static void crc_and_request() {
  const std::uint8_t sample[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x01};
  CHECK(crc16_modbus(sample, sizeof sample) == 0x0A84);   // the textbook frame 01 03 00 00 00 01 84 0A
  CHECK(crc16_modbus(sample, 0) == 0xFFFF);
  const std::vector<std::uint8_t> ask = modbus_read(1, 0, 1);
  CHECK(ask.size() == 8 && ask[6] == 0x84 && ask[7] == 0x0A);
  const std::vector<std::uint8_t> wide = modbus_read(7, 0x0210, 18);
  CHECK(wide[0] == 7 && wide[1] == 3 && wide[2] == 0x02 && wide[3] == 0x10 && wide[4] == 0 && wide[5] == 18);
}

static void smg2_cycle() {
  ModbusDriver d(ModbusMap::kSmg2);
  CHECK(d.inverter());
  CHECK(d.begin() == modbus_read(1, 201, 34));
  CHECK(std::string(d.command()) == "registers 201..234");
  // noise before the frame is ignored
  std::vector<std::uint8_t> next;
  CHECK(d.feed(0x55, next) == Rx::kMore && d.feed(0x00, next) == Rx::kMore);
  feed::Heard h = feed::bytes(d, feed::modbus_reply(1, smg2_main()));
  CHECK(h.rx == Rx::kNext && h.next == modbus_read(1, 100, 2));
  const Out& o = d.out();
  CHECK(o.mode == 'B' && o.reported_mode == nullptr);
  CHECK(near(o.status.grid_v, 230.0) && near(o.status.grid_hz, 50.0) && near(o.status.out_v, 230.1) && near(o.status.out_hz, 50.0));
  CHECK(near(o.status.out_w, 800) && near(o.status.out_va, 900) && near(o.status.battery_v, 52.0));
  CHECK(near(o.status.pv_v, 300.0) && near(o.status.pv_a, 5.0) && near(o.status.pv_w, 1500) && o.status.has_pv_w);
  CHECK(near(o.status.load_percent, 40) && near(o.status.heatsink_c, 50) && near(o.status.battery_percent, 87));
  CHECK(o.status.scc_charging && o.status.ac_charging && o.status.charging && o.status.load_on);
  CHECK(near(o.status.battery_charge_a, 10.0) && near(o.status.battery_discharge_a, 0));
  // the fault bits 0 and 5 become named bits, the warning bits become their names (bit 2 has no name)
  h = feed::bytes(d, feed::modbus_reply(1, {0x0000, 0x0021}));
  CHECK(h.rx == Rx::kNext && h.next == modbus_read(1, 108, 2));
  CHECK(has(d.out(), "fault_bit_0") && has(d.out(), "fault_bit_5") && !d.out().warnings_known);
  h = feed::bytes(d, feed::modbus_reply(1, {0x0000, 0x0406}));
  CHECK(h.rx == Rx::kDone);
  CHECK(has(d.out(), "mains_waveform") && has(d.out(), "overload") && d.out().warnings.size() == 4 && d.out().warnings_known);
  CHECK(!d.layout_unsupported());
  // a new cycle starts clean, and the unit now charges from the grid and discharges the battery
  CHECK(d.begin() == modbus_read(1, 201, 34));
  CHECK(d.out().warnings.empty());
  std::vector<std::uint16_t> r = smg2_main();
  r[static_cast<std::size_t>(232 - 201)] = 0xFFF6;   // -1.0 A
  r[0] = 4; r[static_cast<std::size_t>(226 - 201)] = 60; r[static_cast<std::size_t>(227 - 201)] = 20;
  h = feed::bytes(d, feed::modbus_reply(1, r));
  CHECK(h.rx == Rx::kNext && d.out().reported_mode != nullptr && std::string(d.out().reported_mode) == "bypass" && d.out().mode == 'L');
  CHECK(near(d.out().status.battery_discharge_a, 1.0) && near(d.out().status.battery_charge_a, 0) && !d.out().status.charging && near(d.out().status.heatsink_c, 60));
  // the charging mode and a mode beyond the table
  CHECK(d.begin() == modbus_read(1, 201, 34));
  r[0] = 5;
  feed::bytes(d, feed::modbus_reply(1, r));
  CHECK(std::string(d.out().reported_mode) == "charging" && d.out().mode == 'L');
  CHECK(d.begin() == modbus_read(1, 201, 34));
  r[0] = 40;
  feed::bytes(d, feed::modbus_reply(1, r));
  CHECK(d.out().mode == 0 && d.out().reported_mode == nullptr);
  // every fault bit set: the list stops at 32 names
  CHECK(d.begin() == modbus_read(1, 201, 34));
  feed::bytes(d, feed::modbus_reply(1, smg2_main()));
  feed::bytes(d, feed::modbus_reply(1, {0xFFFF, 0xFFFF}));
  CHECK(d.out().warnings.size() == 32);
}

static void smg2_spoiled_frames() {
  ModbusDriver d(ModbusMap::kSmg2);
  d.begin();
  // a wrong CRC loses the cycle
  std::vector<std::uint8_t> frame = feed::modbus_reply(1, smg2_main());
  frame.back() ^= 0xFF;
  feed::Heard h = feed::bytes(d, frame);
  CHECK(h.rx == Rx::kBad && std::string(d.error()) == "crc");
  // a refusal of the essential block loses it too
  d.begin();
  h = feed::bytes(d, refusal(1, 2));
  CHECK(h.rx == Rx::kBad && std::string(d.error()) == "nak");
  // the header of another answer (function 4, a count that is not the block's) is dropped and the real one still comes
  d.begin();
  h = feed::bytes(d, {0x01, 0x04, 0x44});
  CHECK(h.rx == Rx::kMore);
  h = feed::bytes(d, {0x01, 0x03, 0x10});
  CHECK(h.rx == Rx::kMore);
  h = feed::bytes(d, feed::modbus_reply(1, smg2_main()));
  CHECK(h.rx == Rx::kNext);
  // an optional block that is refused is left out, the next one is asked; the cycle then ends well
  h = feed::bytes(d, refusal(1, 2));
  CHECK(h.rx == Rx::kNext && h.next == modbus_read(1, 108, 2));
  h = feed::silence(d);
  CHECK(h.rx == Rx::kDone && std::string(d.error()).empty());
  // the essential block that is not answered
  d.begin();
  h = feed::silence(d);
  CHECK(h.rx == Rx::kBad && std::string(d.error()) == "timeout");
  // another slave's answer (the address is another) is noise, whatever its length
  ModbusDriver other(ModbusMap::kSmg2, 7);
  CHECK(other.begin() == modbus_read(7, 201, 34));
  h = feed::bytes(other, feed::modbus_reply(1, smg2_main()));
  CHECK(h.rx == Rx::kMore);
  h = feed::bytes(other, feed::modbus_reply(7, smg2_main()));
  CHECK(h.rx == Rx::kNext);
}

static void layout_guard() {
  // the unit says a layout this driver reads
  ModbusDriver d(ModbusMap::kSmg2);
  d.set_layout_guard(true);
  CHECK(d.begin() == modbus_read(1, 184, 1));
  CHECK(std::string(d.command()) == "register 184 (register map)");
  feed::Heard h = feed::bytes(d, feed::modbus_reply(1, {0}));
  CHECK(h.rx == Rx::kNext && h.next == modbus_read(1, 201, 34) && d.layout() == 0 && !d.layout_unsupported());
  CHECK(d.begin() == modbus_read(1, 201, 34));   // known: not asked again
  // a unit with another map: its figures are not read, and the question is asked again every cycle
  ModbusDriver other(ModbusMap::kSmg2);
  other.set_layout_guard(true);
  other.begin();
  h = feed::bytes(other, feed::modbus_reply(1, {5}));
  CHECK(h.rx == Rx::kBad && std::string(other.error()) == "layout" && other.layout_unsupported() && other.layout() == 5);
  CHECK(other.begin() == modbus_read(1, 184, 1));
  h = feed::bytes(other, feed::modbus_reply(1, {1}));
  CHECK(h.rx == Rx::kNext && !other.layout_unsupported());
  // a corrupted answer to the question
  ModbusDriver spoiled(ModbusMap::kSmg2);
  spoiled.set_layout_guard(true);
  spoiled.begin();
  std::vector<std::uint8_t> frame = feed::modbus_reply(1, {0});
  frame[3] ^= 0x01;
  h = feed::bytes(spoiled, frame);
  CHECK(h.rx == Rx::kBad && std::string(spoiled.error()) == "crc");
  // an older unit has no register 184: refused, or not answered; after two tries it is not asked again
  ModbusDriver old(ModbusMap::kSmg2);
  old.set_layout_guard(true);
  old.begin();
  h = feed::bytes(old, refusal(1, 2));
  CHECK(h.rx == Rx::kNext && h.next == modbus_read(1, 201, 34));
  CHECK(old.begin() == modbus_read(1, 184, 1));
  h = feed::silence(old);
  CHECK(h.rx == Rx::kNext && h.next == modbus_read(1, 201, 34));
  CHECK(old.begin() == modbus_read(1, 201, 34));
  // the guard is for the SMG family only
  ModbusDriver srne(ModbusMap::kSrneHybrid);
  srne.set_layout_guard(true);
  CHECK(srne.begin() == modbus_read(1, 0x0100, 15));
}

static void srne_hybrid() {
  ModbusDriver d(ModbusMap::kSrneHybrid);
  CHECK(d.begin() == modbus_read(1, 0x0100, 15));
  std::vector<std::uint16_t> a(15, 0);
  a[0] = 80; a[1] = 525; a[2] = 0xFF9C; a[7] = 1200; a[8] = 30; a[9] = 400;   // -10.0 A: the battery charges
  feed::Heard h = feed::bytes(d, feed::modbus_reply(1, a));
  CHECK(h.rx == Rx::kNext && h.next == modbus_read(1, 0x0210, 18));
  CHECK(near(d.out().status.battery_percent, 80) && near(d.out().status.battery_v, 52.5) && near(d.out().status.battery_charge_a, 10.0));
  CHECK(near(d.out().status.pv_v, 120.0) && near(d.out().status.pv_a, 3.0) && near(d.out().status.pv_w, 400) && d.out().status.charging && d.out().status.scc_charging);
  std::vector<std::uint16_t> b(18, 0);
  b[0] = 4; b[2] = 3800; b[3] = 2300; b[5] = 5000; b[6] = 2301; b[8] = 5000; b[11] = 700; b[12] = 800; b[14] = 5; b[15] = 35; b[16] = 400; b[17] = 450;
  h = feed::bytes(d, feed::modbus_reply(1, b));
  CHECK(h.rx == Rx::kNext && h.next == modbus_read(1, 0x0204, 4));
  CHECK(d.out().mode == 'L' && near(d.out().status.bus_v, 380.0) && near(d.out().status.grid_v, 230.0) && near(d.out().status.grid_hz, 50.0));
  CHECK(near(d.out().status.out_v, 230.1) && near(d.out().status.out_w, 700) && near(d.out().status.out_va, 800) && d.out().status.ac_charging);
  CHECK(near(d.out().status.load_percent, 35) && near(d.out().status.heatsink_c, 45.0) && d.out().status.load_on);
  h = feed::bytes(d, feed::modbus_reply(1, {0, 7, 0, 7}));
  CHECK(h.rx == Rx::kDone && d.out().warnings.size() == 1 && has(d.out(), "fault_code_7") && d.out().warnings_known);

  // the battery discharges, the mode is beyond the table, the optional block is not answered
  CHECK(d.begin() == modbus_read(1, 0x0100, 15));
  a[2] = 50;
  feed::bytes(d, feed::modbus_reply(1, a));
  CHECK(near(d.out().status.battery_discharge_a, 5.0) && near(d.out().status.battery_charge_a, 0) && !d.out().status.charging && !d.out().status.scc_charging);
  b[0] = 11;
  h = feed::bytes(d, feed::modbus_reply(1, b));
  CHECK(d.out().mode == 0 && h.rx == Rx::kNext);
  h = feed::silence(d);
  CHECK(h.rx == Rx::kDone && !d.out().warnings_known);

  // a refused essential block (the second of this map) loses the cycle
  CHECK(d.begin() == modbus_read(1, 0x0100, 15));
  feed::bytes(d, feed::modbus_reply(1, a));
  h = feed::bytes(d, refusal(1, 3));
  CHECK(h.rx == Rx::kBad && std::string(d.error()) == "nak");
}

static void srne_mppt() {
  ModbusDriver d(ModbusMap::kSrneMppt);
  CHECK(!d.layout_unsupported());
  CHECK(d.begin() == modbus_read(1, 0x0100, 10));
  std::vector<std::uint16_t> a(10, 0);
  a[0] = 90; a[1] = 270; a[2] = 150; a[3] = 0x1E19; a[7] = 1000; a[8] = 60; a[9] = 600;
  feed::Heard h = feed::bytes(d, feed::modbus_reply(1, a));
  CHECK(h.rx == Rx::kNext && h.next == modbus_read(1, 0x010B, 3));
  const Out& o = d.out();
  CHECK(near(o.status.battery_percent, 90) && near(o.status.battery_v, 27.0) && near(o.status.battery_charge_a, 15.0) && near(o.status.heatsink_c, 30));
  CHECK(near(o.status.pv_v, 100.0) && near(o.status.pv_a, 6.0) && near(o.status.pv_w, 600) && o.status.charging && o.status.scc_charging);
  h = feed::bytes(d, feed::modbus_reply(1, {1, 0x0000, 0x0005}));
  CHECK(h.rx == Rx::kDone && has(d.out(), "fault_bit_0") && has(d.out(), "fault_bit_2") && d.out().warnings.size() == 2 && d.out().warnings_known);
  // a controller in the cold: the sign bit of the temperature; nothing charging
  CHECK(d.begin() == modbus_read(1, 0x0100, 10));
  a[2] = 0; a[3] = 0x8500;
  feed::bytes(d, feed::modbus_reply(1, a));
  CHECK(near(d.out().status.heatsink_c, -5) && !d.out().status.charging && !d.out().status.scc_charging);
  h = feed::bytes(d, feed::modbus_reply(1, {0, 0, 0}));
  CHECK(h.rx == Rx::kDone && d.out().warnings.empty());
}

// Bytes from a generator with a fixed seed: whatever arrives, the driver neither stops nor gives a state the poller cannot read.
static void fuzz_with_a_fixed_seed() {
  std::uint32_t state = 0x2545F491u;
  const auto next_byte = [&state]() {
    state ^= state << 13; state ^= state >> 17; state ^= state << 5;
    return static_cast<std::uint8_t>(state >> 11);
  };
  for (const ModbusMap map : {ModbusMap::kSmg2, ModbusMap::kSrneHybrid, ModbusMap::kSrneMppt}) {
    ModbusDriver d(map);
    d.set_layout_guard(map == ModbusMap::kSmg2);
    int finished = 0, failed = 0;
    d.begin();
    std::vector<std::uint8_t> next;
    for (int i = 0; i < 40000; ++i) {
      // every fourth byte is the address the driver waits for, so that frames begin often
      const std::uint8_t byte = (i % 4 == 0) ? 1 : (i % 4 == 1 ? 3 : next_byte());
      const Rx rx = d.feed(byte, next);
      CHECK(d.error() != nullptr && d.command() != nullptr);
      if (rx == Rx::kDone) { ++finished; d.begin(); }
      if (rx == Rx::kBad) { ++failed; d.begin(); }
      if (i % 997 == 0) { const Rx t = d.timeout(next); if (t != Rx::kNext) d.begin(); }
    }
    CHECK(finished == 0 && failed > 0);   // noise is refused, never read as an answer
  }
  // frames of the right size and a good CRC with any register content are read, never refused
  ModbusDriver d(ModbusMap::kSmg2);
  for (int round = 0; round < 200; ++round) {
    d.begin();
    std::vector<std::uint16_t> regs(34);
    for (std::uint16_t& r : regs) r = static_cast<std::uint16_t>((next_byte() << 8) | next_byte());
    const feed::Heard h = feed::bytes(d, feed::modbus_reply(1, regs));
    CHECK(h.rx == Rx::kNext);
    CHECK(d.out().status.load_percent >= 0 && d.out().status.load_percent <= 200 && d.out().status.battery_v >= 0 && d.out().status.battery_v <= 1000);
  }
}

int main() {
  crc_and_request();
  smg2_cycle();
  smg2_spoiled_frames();
  layout_guard();
  srne_hybrid();
  srne_mppt();
  fuzz_with_a_fixed_seed();
  FINISH("test_driver_modbus");
}
