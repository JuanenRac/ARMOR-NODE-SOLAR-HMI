// ARMOR-NODE-SOLAR-HMI host tests - the VE.Direct driver: the text blocks of a battery monitor, a solar charger and a Phoenix inverter (with their checksum), the blocks that are
// heard from their middle, the hexadecimal frames that arrive in between, the hexadecimal driver of a monitor and a fuzz run with a fixed seed.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "../core/driver_vedirect.hpp"
#include "check.hpp"
#include "driver_feed.hpp"

using namespace armor::solar::drivers;
using feed::near;
using Fields = std::vector<std::pair<std::string, std::string>>;

// A text block as the equipment sends it: "\r\n<label>\t<value>" lines and the checksum line, whose byte makes the sum of the whole block zero.
static std::vector<std::uint8_t> block(const Fields& fields, int checksum_error = 0) {
  std::string text;
  for (const auto& field : fields) text += "\r\n" + field.first + "\t" + field.second;
  text += "\r\nChecksum\t";
  unsigned sum = 0;
  for (const char c : text) sum += static_cast<std::uint8_t>(c);
  std::vector<std::uint8_t> out(text.begin(), text.end());
  out.push_back(static_cast<std::uint8_t>((256 - (sum & 0xFF) + static_cast<unsigned>(checksum_error)) & 0xFF));
  return out;
}

static bool has(const Out& out, const char* warning) {
  for (const std::string& w : out.warnings) if (w == warning) return true;
  return false;
}

static void monitor() {
  VedirectDriver d(VedirectUse::kMonitor);
  CHECK(!d.inverter());
  CHECK(d.begin().empty() && std::string(d.command()) == "listening");
  feed::Heard h = feed::bytes(d, block({{"PID", "0x203"}, {"V", "26200"}, {"I", "-1500"}, {"SOC", "855"}, {"T", "25"}, {"Alarm", "OFF"}, {"H1", "-5"}}));
  CHECK(h.rx == Rx::kDone);
  CHECK(d.out().modules.size() == 1);
  const auto& m = d.out().modules[0];
  CHECK(near(m.voltage_v, 26.2) && near(m.current_a, -1.5) && m.soc_percent == 86 && m.has_temperature && near(m.temperature_c, 25));
  CHECK(m.system_alarm_state == "Normal" && m.base_state == "Dischg");
  // an alarm, no temperature, no state of charge, no current
  CHECK(d.begin().empty());
  h = feed::bytes(d, block({{"V", "12000"}, {"Alarm", "ON"}}));
  CHECK(h.rx == Rx::kDone && d.out().modules[0].system_alarm_state == "Alarm" && !d.out().modules[0].has_temperature && d.out().modules[0].soc_percent == -1);
  // the history block of a monitor has no voltage: it is not the one wanted; a block that does not add up is waited out
  CHECK(feed::bytes(d, block({{"H1", "-5"}, {"H2", "-3"}})).rx == Rx::kMore);
  CHECK(feed::bytes(d, block({{"V", "12000"}}, 3)).rx == Rx::kMore);
  // a number that is not a number leaves the field out, so the block has no voltage
  CHECK(feed::bytes(d, block({{"V", "12x00"}, {"I", "1"}})).rx == Rx::kMore);
  CHECK(feed::bytes(d, block({{"V", ""}, {"I", "1"}})).rx == Rx::kMore);
  CHECK(feed::bytes(d, block({{"V", "9999999999"}})).rx == Rx::kMore);
  // the first block heard from its middle does not add up; the next one does
  std::vector<std::uint8_t> whole = block({{"V", "13000"}, {"I", "0"}, {"SOC", "1000"}});
  const std::vector<std::uint8_t> tail(whole.begin() + 9, whole.end());
  CHECK(feed::bytes(d, tail).rx == Rx::kMore);
  h = feed::bytes(d, whole);
  CHECK(h.rx == Rx::kDone && d.out().modules[0].soc_percent == 100 && d.out().modules[0].base_state == "Idle");
  // a label and a value longer than the buffers are cut, and the block is still read
  h = feed::bytes(d, block({{"AVERYLONGLABELTHATDOESNOTFIT", "1"}, {"SER#", "HQ2000ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"}, {"V", "12500"}}));
  CHECK(h.rx == Rx::kDone && near(d.out().modules[0].voltage_v, 12.5));
  // a hexadecimal frame between the lines is passed over
  std::vector<std::uint8_t> mixed;
  const std::string hex = ":7ED8D00A00F4\n";
  const std::vector<std::uint8_t> body = block({{"V", "24100"}, {"I", "2000"}});
  mixed.assign(body.begin(), body.begin() + 2);   // "\r\n" opens the first line
  mixed.insert(mixed.end(), hex.begin(), hex.end());
  mixed.insert(mixed.end(), body.begin() + 2, body.end());
  h = feed::bytes(d, mixed);
  CHECK(h.rx == Rx::kDone && near(d.out().modules[0].voltage_v, 24.1) && d.out().modules[0].base_state == "Charge");
  // nothing heard in time
  h = feed::silence(d);
  CHECK(h.rx == Rx::kBad && std::string(d.error()) == "timeout");
  // the bool form of the constructor
  VedirectDriver charger(true), plain(false);
  CHECK(charger.inverter() && !plain.inverter());
}

static void charger() {
  VedirectDriver d(VedirectUse::kCharger);
  CHECK(d.inverter());
  d.begin();
  feed::Heard h = feed::bytes(d, block({{"V", "13500"}, {"I", "5000"}, {"VPV", "80000"}, {"PPV", "120"}, {"CS", "3"}, {"ERR", "0"}}));
  CHECK(h.rx == Rx::kDone);
  const Out& o = d.out();
  CHECK(near(o.status.battery_v, 13.5) && near(o.status.battery_charge_a, 5.0) && near(o.status.battery_discharge_a, 0) && near(o.status.pv_v, 80.0) && near(o.status.pv_w, 120));
  CHECK(o.status.has_pv_w && o.status.scc_charging && o.status.charging && near(o.status.pv_a, 1.5) && o.status.pv_a_calculated);
  CHECK(o.mode == 0 && o.warnings.empty() && o.warnings_known);
  // an error, a fault state, a battery that discharges (a charger with a load output)
  d.begin();
  h = feed::bytes(d, block({{"V", "13500"}, {"I", "-2500"}, {"VPV", "0"}, {"PPV", "0"}, {"CS", "2"}, {"ERR", "17"}}));
  CHECK(h.rx == Rx::kDone && d.out().mode == 'F' && has(d.out(), "charger_error_17") && near(d.out().status.battery_discharge_a, 2.5) && !d.out().status.charging);
  CHECK(near(d.out().status.pv_a, 0));
  d.begin();
  h = feed::bytes(d, block({{"V", "13500"}, {"CS", "0"}, {"ERR", "-3"}}));
  CHECK(h.rx == Rx::kDone && d.out().mode == 'S' && has(d.out(), "charger_error_0"));
  // the equalise state charges; the error is not told: the warnings are not known
  d.begin();
  h = feed::bytes(d, block({{"V", "13500"}, {"CS", "7"}}));
  CHECK(h.rx == Rx::kDone && d.out().status.charging && !d.out().warnings_known && near(d.out().status.pv_v, 0));
  // neither the panel voltage nor the state: not a charger block
  d.begin();
  CHECK(feed::bytes(d, block({{"V", "13500"}, {"I", "100"}})).rx == Rx::kMore);
}

static void inverter() {
  VedirectDriver d(VedirectUse::kInverter);
  CHECK(d.inverter());
  d.begin();
  feed::Heard h = feed::bytes(d, block({{"V", "12800"}, {"AC_OUT_V", "23000"}, {"AC_OUT_I", "15"}, {"AC_OUT_S", "345"}, {"MODE", "2"}, {"AR", "1"}, {"WARN", "4"}}));
  CHECK(h.rx == Rx::kDone);
  CHECK(near(d.out().status.battery_v, 12.8) && near(d.out().status.out_v, 230.0) && near(d.out().status.out_va, 345) && near(d.out().status.out_w, 345) && near(d.out().status.out_a, 1.5));
  CHECK(d.out().mode == 'B' && d.out().status.load_on && d.out().reported_mode == nullptr && d.out().warnings_known);
  CHECK(has(d.out(), "battery_low") && has(d.out(), "battery_low_soc") && d.out().warnings.size() == 2);
  // no apparent power: it is worked out from the current; the eco mode is reported as such
  d.begin();
  h = feed::bytes(d, block({{"V", "12800"}, {"AC_OUT_V", "23000"}, {"AC_OUT_I", "20"}, {"MODE", "5"}}));
  CHECK(h.rx == Rx::kDone && near(d.out().status.out_va, 460) && d.out().mode == 'H' && std::string(d.out().reported_mode) == "eco" && d.out().status.load_on);
  // neither the power nor the current; an alarm word that is not a number; the inverter mode, the "off" mode and an unknown one
  d.begin();
  h = feed::bytes(d, block({{"V", "12800"}, {"AC_OUT_V", "23000"}, {"MODE", "4"}, {"AR", "x"}, {"WARN", "y"}}));
  CHECK(h.rx == Rx::kDone && near(d.out().status.out_va, 0) && d.out().mode == 'D' && !d.out().status.load_on && d.out().warnings.empty());
  d.begin();
  h = feed::bytes(d, block({{"V", "12800"}, {"AC_OUT_V", "23000"}, {"MODE", "253"}}));
  CHECK(h.rx == Rx::kDone && d.out().mode == 'H');
  d.begin();
  h = feed::bytes(d, block({{"V", "12800"}, {"AC_OUT_V", "23000"}}));
  CHECK(h.rx == Rx::kDone && d.out().mode == 0);
  // every reason bit set: the fourteen names
  d.begin();
  h = feed::bytes(d, block({{"V", "12800"}, {"AC_OUT_V", "23000"}, {"AR", "16383"}}));
  CHECK(h.rx == Rx::kDone && d.out().warnings.size() == 14);
  // no output voltage: not an inverter block
  d.begin();
  CHECK(feed::bytes(d, block({{"V", "12800"}, {"AC_OUT_S", "100"}})).rx == Rx::kMore);
}

// The check byte of a hexadecimal frame: the command digit, the bytes and the check add up to 0x55.
static std::string hex_frame(char command, const std::vector<std::uint8_t>& bytes, int check_error = 0) {
  unsigned sum = static_cast<unsigned>(command - '0');
  for (const std::uint8_t b : bytes) sum += b;
  const std::uint8_t check = static_cast<std::uint8_t>(0x55 - sum + static_cast<unsigned>(check_error));
  static const char kDigits[] = "0123456789ABCDEF";
  std::string out = ":";
  out += command;
  for (const std::uint8_t b : bytes) { out += kDigits[b >> 4]; out += kDigits[b & 15]; }
  out += kDigits[check >> 4];
  out += kDigits[check & 15];
  return out + "\n";
}

// The answer of the monitor to a "get" of a register: id (low byte first), flags, and the value (low byte first).
static std::string answer(std::uint16_t id, std::uint8_t flags, std::uint32_t value, int size, int check_error = 0) {
  std::vector<std::uint8_t> bytes{static_cast<std::uint8_t>(id), static_cast<std::uint8_t>(id >> 8), flags};
  for (int i = 0; i < size; ++i) bytes.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
  return hex_frame('7', bytes, check_error);
}

static void hex_monitor() {
  const std::vector<std::uint8_t> ask = VedirectHexDriver::request(0xED8D);
  CHECK(std::string(ask.begin(), ask.end()) == ":78DED00D4\n");
  VedirectHexDriver d;
  CHECK(!d.inverter());
  CHECK(d.begin() == ask && std::string(d.command()) == "0xED8D voltage");
  // our own question heard back on the line is not an answer; a text block in between is passed over
  CHECK(feed::bytes(d, ask).rx == Rx::kMore);
  CHECK(feed::bytes(d, block({{"V", "26200"}})).rx == Rx::kMore);
  feed::Heard h = feed::text(d, answer(0xED8D, 0, 2600, 2));
  CHECK(h.rx == Rx::kNext && h.next == VedirectHexDriver::request(0xED8F) && std::string(d.command()) == "0xED8F current");
  h = feed::text(d, answer(0xED8F, 0, 0xFF9C, 2));   // -10.0 A
  CHECK(h.rx == Rx::kNext && h.next == VedirectHexDriver::request(0x0FFF));
  // the answer of another register is not the one asked
  CHECK(feed::text(d, answer(0xEDEC, 0, 29815, 2)).rx == Rx::kMore);
  h = feed::text(d, answer(0x0FFF, 0, 8500, 2));
  CHECK(h.rx == Rx::kNext && h.next == VedirectHexDriver::request(0xEDEC));
  h = feed::text(d, answer(0xEDEC, 0, 29815, 2));   // 298.15 K: 25 C
  CHECK(h.rx == Rx::kNext && h.next == VedirectHexDriver::request(0x1000));
  h = feed::text(d, answer(0x1000, 0, 100, 4));
  CHECK(h.rx == Rx::kNext && h.next == VedirectHexDriver::request(0x0303));
  h = feed::text(d, answer(0x0303, 0, 42, 2));
  CHECK(h.rx == Rx::kDone);
  CHECK(d.out().modules.size() == 1);
  const auto& m = d.out().modules[0];
  CHECK(near(m.voltage_v, 26.0) && near(m.current_a, -10.0) && m.soc_percent == 85 && m.has_temperature && near(m.temperature_c, 25.0, 0.01));
  CHECK(near(m.full_capacity_ah, 100) && m.cycles == 42 && m.base_state == "Dischg");

  // values the monitor does not know: the figure is left out
  CHECK(d.begin() == ask);
  CHECK(feed::text(d, answer(0xED8D, 0, 2600, 2)).rx == Rx::kNext);
  CHECK(feed::text(d, answer(0xED8F, 0, 0x7FFF, 2)).rx == Rx::kNext);
  CHECK(feed::text(d, answer(0x0FFF, 0, 0xFFFF, 2)).rx == Rx::kNext);
  CHECK(feed::text(d, answer(0xEDEC, 0, 0xFFFF, 2)).rx == Rx::kNext);
  CHECK(feed::text(d, answer(0x1000, 0, 0x7FFF, 2)).rx == Rx::kNext);
  CHECK(feed::text(d, answer(0x0303, 0, 1000001, 4)).rx == Rx::kDone);
  CHECK(!d.out().modules[0].has_temperature && d.out().modules[0].soc_percent == -1 && d.out().modules[0].cycles != 1000001);

  // the voltage is essential: a spoiled check, a refusal and silence lose the cycle
  CHECK(d.begin() == ask);
  CHECK(feed::text(d, answer(0xED8D, 0, 2600, 2, 1)).rx == Rx::kBad && std::string(d.error()) == "crc");
  CHECK(d.begin() == ask);
  CHECK(feed::text(d, answer(0xED8D, 1, 0, 2)).rx == Rx::kBad && std::string(d.error()) == "nak");
  CHECK(d.begin() == ask);
  CHECK(feed::silence(d).rx == Rx::kBad && std::string(d.error()) == "timeout");
  // a register after it that is spoiled, refused or not answered is left out
  CHECK(d.begin() == ask);
  feed::text(d, answer(0xED8D, 0, 2600, 2));
  CHECK(feed::text(d, answer(0xED8F, 0, 5, 2, 1)).rx == Rx::kNext);
  CHECK(feed::text(d, answer(0x0FFF, 1, 0, 2)).rx == Rx::kNext);
  CHECK(feed::silence(d).rx == Rx::kNext);   // the temperature
  CHECK(feed::silence(d).rx == Rx::kNext);   // the capacity
  CHECK(feed::silence(d).rx == Rx::kDone);   // the cycles
  CHECK(d.out().modules.size() == 1 && near(d.out().modules[0].voltage_v, 26.0));
}

static void hex_noise() {
  VedirectHexDriver d;
  d.begin();
  std::vector<std::uint8_t> next;
  // bytes before the colon, a carriage return, a line that is too long, a line of an even length, a short one, another command, a digit that is not hexadecimal
  CHECK(d.feed('x', next) == Rx::kMore);
  CHECK(feed::text(d, ":78DED00D4\r\n").rx == Rx::kMore);
  CHECK(feed::text(d, ":7" + std::string(40, 'A') + "\n").rx == Rx::kMore);
  CHECK(feed::text(d, ":78D\n").rx == Rx::kBad);   // a whole line whose check does not add up
  CHECK(feed::text(d, ":7\n").rx == Rx::kMore);
  CHECK(feed::text(d, ":A8DED00D4\n").rx == Rx::kMore);
  CHECK(feed::text(d, ":78DEG00D4\n").rx == Rx::kMore);
  // a new colon starts the line over
  CHECK(feed::text(d, ":78DE:78DED00D4\n").rx == Rx::kMore);
  CHECK(feed::text(d, answer(0xED8D, 0, 2600, 2)).rx == Rx::kNext);
}

// Bytes from a generator with a fixed seed.
static void fuzz_with_a_fixed_seed() {
  std::uint32_t state = 0x1B873593u;
  const auto next_byte = [&state]() {
    state ^= state << 13; state ^= state >> 17; state ^= state << 5;
    return static_cast<std::uint8_t>(state >> 9);
  };
  static const char kAlphabet[] = "\r\n\t:ABCDEF0123456789VIPCSTAR_OUMDEW-Checksum";
  for (int use = 0; use < 4; ++use) {
    VedirectDriver monitor_d(VedirectUse::kMonitor), charger_d(VedirectUse::kCharger), inverter_d(VedirectUse::kInverter);
    VedirectHexDriver hex_d;
    Driver* drivers[4] = {&monitor_d, &charger_d, &inverter_d, &hex_d};
    Driver& d = *drivers[use];
    d.begin();
    std::vector<std::uint8_t> next;
    for (int i = 0; i < 40000; ++i) {
      const std::uint8_t byte = (i % 3 == 0) ? static_cast<std::uint8_t>(kAlphabet[next_byte() % (sizeof kAlphabet - 1)]) : next_byte();
      const Rx rx = d.feed(byte, next);
      CHECK(d.error() != nullptr);
      if (rx == Rx::kDone || rx == Rx::kBad) d.begin();
      if (i % 1009 == 0) { d.timeout(next); d.begin(); }
    }
  }
  // whole blocks with random figures are read, with any figure held in the limits of the message
  VedirectDriver d(VedirectUse::kMonitor);
  for (int round = 0; round < 200; ++round) {
    d.begin();
    const std::string v = std::to_string(static_cast<long>(next_byte()) * 1000);
    const std::string i = std::to_string(static_cast<long>(next_byte()) * 100 - 12000);
    const feed::Heard h = feed::bytes(d, block({{"V", v}, {"I", i}, {"SOC", std::to_string(static_cast<int>(next_byte()) * 5)}, {"T", std::to_string(static_cast<int>(next_byte()) - 100)}}));
    CHECK(h.rx == Rx::kDone);
    CHECK(d.out().modules[0].soc_percent >= -1 && d.out().modules[0].soc_percent <= 100);
  }
}

int main() {
  monitor();
  charger();
  inverter();
  hex_monitor();
  hex_noise();
  fuzz_with_a_fixed_seed();
  FINISH("test_driver_vedirect");
}
