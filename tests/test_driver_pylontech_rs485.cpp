// ARMOR-NODE-SOLAR-HMI host tests - the Pylontech RS485 driver against a simulated stack: the analogue values of a master and of batteries at their own addresses, the limits, the
// parameters, the maker, the serial numbers and the alarms of every module, the answers that are spoiled, refused or missing, the questions given up on and a fuzz run with a fixed seed.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "../core/driver_pylontech_rs485.hpp"
#include "check.hpp"
#include "driver_feed.hpp"

using namespace armor::solar;
using namespace armor::solar::drivers;
using pylontech::hex;

using Responder = std::function<std::string(const pylontech::Frame&)>;

static std::string reply(unsigned address, unsigned code, const std::string& info) { return pylontech::build_frame(0x20, address, 0x46, code, info); }

static std::string word(int value) { return hex(static_cast<unsigned>(value) & 0xFFFF, 4); }

// One module of a 0x42 answer: cells at the same voltage, the temperatures in tenths of a degree, the current in tenths of an ampere.
static std::string module_info(int cells, int cell_mv, const std::vector<int>& temperatures_dc, int current_da, int voltage_mv, int remaining_mah, int total_mah, int cycles, int items = 2) {
  std::string out = hex(static_cast<unsigned>(cells), 2);
  for (int i = 0; i < cells; ++i) out += word(cell_mv);
  out += hex(static_cast<unsigned>(temperatures_dc.size()), 2);
  for (const int dc : temperatures_dc) out += word(dc + 2731);
  out += word(current_da) + word(voltage_mv) + word(remaining_mah) + hex(static_cast<unsigned>(items), 2) + word(total_mah) + word(cycles);
  return out;
}

static std::string management_info() { return "02" + word(53200) + word(44000) + word(500) + word(-500) + hex(0xC0, 2); }

static std::string parameters_info() {
  return "02" + word(3650) + word(3000) + word(2800) + word(2731 + 450) + word(2731) + word(200) + word(54000) + word(44000) + word(42000) + word(2731 + 450) + word(2731 - 200) + word(-200);
}

static std::string text_bytes(const std::string& text, std::size_t size) {
  std::string out;
  for (std::size_t i = 0; i < size; ++i) out += hex(i < text.size() ? static_cast<std::uint8_t>(text[i]) : 0x20, 2);
  return out;
}

static std::string maker_info() { return text_bytes("US3000C", 10) + hex(1, 2) + hex(7, 2) + text_bytes("PYLON", 20); }

static std::string serial_info(const std::string& asked, const std::string& serial) { return asked + text_bytes(serial, 16); }

static std::string alarms_info(const std::vector<int>& cells, const std::vector<int>& temperatures, int status1) {
  std::string out = "0002" + hex(static_cast<unsigned>(cells.size()), 2);
  for (const int c : cells) out += hex(static_cast<unsigned>(c), 2);
  out += hex(static_cast<unsigned>(temperatures.size()), 2);
  for (const int t : temperatures) out += hex(static_cast<unsigned>(t), 2);
  return out + "000000" + hex(static_cast<unsigned>(status1), 2) + "00000000";
}

// The cycle of the poller: ask, hear the question back (a half duplex line), answer or let the time run out, until the driver is done or fails.
static Rx run_cycle(PylontechRs485Driver& d, const Responder& respond, std::vector<std::string>* asked = nullptr) {
  std::vector<std::uint8_t> ask = d.begin();
  for (int step = 0; step < 80; ++step) {
    if (asked != nullptr) asked->push_back(d.command());
    const std::string text(ask.begin(), ask.end());
    pylontech::Frame request;
    CHECK(pylontech::parse_frame(text, request));
    CHECK(feed::text(d, text).rx == Rx::kMore);
    const std::string answer = respond(request);
    feed::Heard heard = answer.empty() ? feed::silence(d) : feed::text(d, "  " + answer);
    if (heard.rx != Rx::kNext) return heard.rx;
    ask = heard.next;
  }
  return Rx::kMore;
}

static bool says(const std::vector<std::string>& asked, const char* what) {
  for (const std::string& a : asked) if (a == what) return true;
  return false;
}

static void the_reading_commands() {
  CHECK(PylontechRs485Driver::read_only(0x42) && PylontechRs485Driver::read_only(0x44) && PylontechRs485Driver::read_only(0x47));
  CHECK(PylontechRs485Driver::read_only(0x51) && PylontechRs485Driver::read_only(0x92) && PylontechRs485Driver::read_only(0x93));
  CHECK(!PylontechRs485Driver::read_only(0x94) && !PylontechRs485Driver::read_only(0x95) && !PylontechRs485Driver::read_only(0x2A));
  PylontechRs485Driver d;
  CHECK(!d.inverter());
  // the first question is the analogue values of the whole stack of the master at address 2
  const std::vector<std::uint8_t> ask = d.begin();
  CHECK(std::string(ask.begin(), ask.end()) == pylontech::build_frame(0x20, 2, 0x46, 0x42, "FF"));
  CHECK(std::string(d.command()) == "RS485 analogue values (0x42)");
}

static void master_with_everything() {
  PylontechRs485Driver d;
  d.set_extended(true);
  const std::string two = "0002" + module_info(15, 3400, {250, 260, 255, 258, 270}, 105, 51000, 25000, 50000, 120) + module_info(15, 3410, {240, 250, 251, 252, 253, 254}, -30, 51200, 40000, 50000, 99);
  int serial_asked = 0;
  const Responder stack = [&](const pylontech::Frame& rq) -> std::string {
    switch (rq.cid2) {
      case 0x42: return rq.address == 2 && rq.info == "FF" ? reply(2, 0, two) : std::string();
      case 0x92: return reply(2, 0, management_info());
      case 0x47: return reply(2, 0, parameters_info());
      case 0x51: return reply(2, 0, maker_info());
      case 0x93: ++serial_asked; return reply(2, 0, serial_info(rq.info, rq.info == "02" ? "PPTC0000000001" : "PPTC0000000002"));
      case 0x44: return reply(2, 0, alarms_info({0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0}, {0, 0, 1, 0, 2}, rq.info == "02" ? 0x01 : 0x00));
    }
    return std::string();
  };
  std::vector<std::string> asked;
  CHECK(run_cycle(d, stack, &asked) == Rx::kDone);
  CHECK(asked.size() == 8 && serial_asked == 2);
  CHECK(says(asked, "RS485 charge limits (0x92)") && says(asked, "RS485 system parameters (0x47)") && says(asked, "RS485 maker information (0x51)"));
  CHECK(says(asked, "RS485 serial number (0x93)") && says(asked, "RS485 alarms (0x44)"));
  const Out& o = d.out();
  CHECK(o.modules.size() == 2);
  const pylontech::Module& a = o.modules[0];
  const pylontech::Module& b = o.modules[1];
  CHECK(a.number == 1 && b.number == 2 && feed::near(a.voltage_v, 51.0) && feed::near(a.current_a, 10.5) && a.cells_v.size() == 15 && a.cycles == 120);
  CHECK(a.soc_percent == 50 && b.soc_percent == 80 && feed::near(a.capacity_ah, 25.0) && feed::near(a.full_capacity_ah, 50.0) && a.base_state == "Charge" && b.base_state == "Dischg");
  CHECK(a.temperature_sensors.size() == 5 && b.temperature_sensors.size() == 6 && std::string(a.temperature_sensors[0].kind) == "bms" && std::string(b.temperature_sensors[5].kind) == "mos");
  CHECK(a.temperature_sensors[2].label == "T3" && a.temperature_sensors[2].state == "Low" && a.temperature_sensors[4].state == "High");
  // the alarms of each module: the first has an over voltage (status bit 0), a cell above its limit and one below it
  CHECK(a.voltage_state == "OV" && a.protecting && !b.protecting && b.voltage_state == "Normal");
  CHECK(a.cell_flags.size() == 2 && a.cell_flags[0].cell == 2 && a.cell_flags[0].word == "High" && a.cell_flags[1].cell == 13 && a.cell_flags[1].word == "Low");
  // the maker and the model of the stack go to the first module, the serial numbers to their own
  CHECK(a.manufacturer == "PYLON" && a.model == "US3000C" && a.soft_version == "1.7");
  CHECK(a.plate.chip != nullptr && a.plate.serial == "PPTC0000000001" && b.plate.serial == "PPTC0000000002");
  // the limits of 0x92 are the stack's own, and the permissions go with them
  CHECK(o.system.valid && feed::near(o.system.charge_voltage_v, 53.2) && feed::near(o.system.discharge_voltage_v, 44.0));
  CHECK(feed::near(o.system.charge_current_a, 50.0) && feed::near(o.system.discharge_current_a, 50.0) && o.system.charge_allowed == 1 && o.system.discharge_allowed == 1 && o.system.force_charge == 0);
  CHECK(feed::near(a.max_charge_a, 50.0) && feed::near(a.max_discharge_a, 50.0));
  // what the stack said of itself is kept for the copy the owner exports
  const std::string book = d.replies().json();
  CHECK(book.find("RS485 0x92") != std::string::npos && book.find("RS485 0x47") != std::string::npos && book.find("RS485 0x51") != std::string::npos);
  CHECK(book.find("RS485 0x93") != std::string::npos && book.find("RS485 0x44") != std::string::npos && book.find("charge_enable=1") != std::string::npos);
  CHECK(d.replies().size() == 5);

  // the next cycle does not ask again what does not change, but the serial numbers are still in the readings
  asked.clear();
  CHECK(run_cycle(d, stack, &asked) == Rx::kDone);
  CHECK(!says(asked, "RS485 system parameters (0x47)") && !says(asked, "RS485 maker information (0x51)") && !says(asked, "RS485 serial number (0x93)") && says(asked, "RS485 alarms (0x44)"));
  CHECK(d.out().modules[1].plate.serial == "PPTC0000000002" && d.out().modules[0].manufacturer == "PYLON");
  // ... until the identity is due again
  for (int i = 0; i < PylontechRs485Driver::kIdentityEvery - 2; ++i) d.begin();
  asked.clear();
  CHECK(run_cycle(d, stack, &asked) == Rx::kDone);
  CHECK(says(asked, "RS485 system parameters (0x47)") && says(asked, "RS485 serial number (0x93)"));
}

static void a_large_module() {
  PylontechRs485Driver d;
  // a module whose capacity comes again in three bytes: 150 Ah of 200 Ah
  std::string module = module_info(16, 3300, {250, 252}, 0, 52800, 0xFFFF, 0xFFFF, 7, 4);
  module += hex(150000, 6) + hex(200000, 6);
  const Responder one = [&](const pylontech::Frame& rq) -> std::string { return rq.cid2 == 0x42 ? reply(2, 0, "0001" + module) : std::string(); };
  CHECK(run_cycle(d, one) == Rx::kDone);
  const pylontech::Module& m = d.out().modules.at(0);
  CHECK(feed::near(m.capacity_ah, 150.0) && feed::near(m.full_capacity_ah, 200.0) && m.soc_percent == 75 && m.base_state == "Idle" && m.temperature_sensors.size() == 2);
  // the limits are not answered: the reading goes out without them
  CHECK(!d.out().system.valid && d.out().modules[0].max_charge_a < 0);
}

static void batteries_at_their_own_addresses() {
  PylontechRs485Driver d;
  d.set_extended(true);
  std::vector<int> wanted{3, 0, 4, 300, -1};
  for (int a = 10; a < 30; ++a) wanted.push_back(a);
  d.set_bus(wanted, false);
  CHECK(d.addresses().size() == PylontechRs485Driver::kMostAddresses && d.addresses()[0] == 3 && d.addresses()[1] == 4);
  d.set_bus({3, 4}, false);
  CHECK(d.addresses().size() == 2);
  // each battery answers for itself; the one at 4 says a cell above its limit
  const Responder bus = [&](const pylontech::Frame& rq) -> std::string {
    const std::string own = hex(rq.address, 2);
    switch (rq.cid2) {
      case 0x42: return reply(rq.address, 0, "00" + own + module_info(15, 3300 + static_cast<int>(rq.address), {250}, 20, 50000, 10000, 50000, 5));
      case 0x92: return reply(rq.address, 0, management_info());
      case 0x47: return reply(rq.address, 0, parameters_info());
      case 0x51: return reply(rq.address, 0, maker_info());
      case 0x93: return reply(rq.address, 0, serial_info(own, "SN" + own));
      case 0x44: return reply(rq.address, 0, alarms_info({0, 0, rq.address == 4 ? 2 : 0}, {0}, 0));
    }
    return std::string();
  };
  std::vector<std::string> asked;
  CHECK(run_cycle(d, bus, &asked) == Rx::kDone);
  CHECK(d.out().modules.size() == 2 && feed::near(d.out().modules[0].cells_v[0], 3.303) && feed::near(d.out().modules[1].cells_v[0], 3.304));
  CHECK(d.out().modules[1].plate.serial == "SN04" && d.out().modules[0].plate.serial == "SN03");
  CHECK(d.out().modules[0].cell_flags.empty() && d.out().modules[1].cell_flags.size() == 1);
  CHECK(asked.size() == 2 + 1 + 1 + 1 + 4);

  // the battery at 4 does not answer: it is left out and the other one is read
  const Responder only_three = [&](const pylontech::Frame& rq) -> std::string { return rq.address == 4 ? std::string() : bus(rq); };
  CHECK(run_cycle(d, only_three) == Rx::kDone && d.out().modules.size() == 1);
  // neither answers: the cycle is lost, with the reason of the last one
  CHECK(run_cycle(d, [](const pylontech::Frame&) { return std::string(); }) == Rx::kBad && std::string(d.error()) == "timeout");
  // the one at 3 refuses and the one at 4 sends rubbish: the reason of the last is kept
  const Responder refused = [&](const pylontech::Frame& rq) -> std::string { return rq.address == 3 ? reply(3, 5, "") : reply(4, 0, "0004FF"); };
  CHECK(run_cycle(d, refused) == Rx::kBad);
}

static void the_lite_profile() {
  // a Dyness or a Turbo Energy knows only 0x42 and 0x47: nothing else is asked, and the limits come from the parameters
  PylontechRs485Driver d;
  d.set_bus({}, true);
  CHECK(d.addresses().size() == 1 && d.addresses()[0] == 2);
  d.set_extended(true);
  const Responder dyness = [&](const pylontech::Frame& rq) -> std::string {
    if (rq.cid2 == 0x42) return reply(2, 0, "0001" + module_info(16, 3320, {250, 260}, -50, 53100, 30000, 50000, 11));
    if (rq.cid2 == 0x47) return reply(2, 0, parameters_info());
    return std::string();
  };
  std::vector<std::string> asked;
  CHECK(run_cycle(d, dyness, &asked) == Rx::kDone);
  CHECK(asked.size() == 2 && says(asked, "RS485 system parameters (0x47)"));
  const Out& o = d.out();
  CHECK(o.system.valid && feed::near(o.system.charge_voltage_v, 54.0) && feed::near(o.system.discharge_voltage_v, 44.0) && feed::near(o.system.charge_current_a, 20.0) && feed::near(o.system.discharge_current_a, 20.0));
  CHECK(feed::near(o.modules[0].max_charge_a, 20.0) && feed::near(o.modules[0].max_discharge_a, 20.0));
  // the cells the battery sends are its cells in series (16 here, 15 in other packs); nothing it does not know (model, maker, serial number, chip) is made up
  CHECK(o.modules[0].cells_v.size() == 16 && o.modules[0].cell_count == 16 && o.modules[0].model.empty() && o.modules[0].manufacturer.empty() && o.modules[0].plate.serial.empty() && o.modules[0].plate.chip == nullptr);
  // limits that are out of any sense are not taken
  PylontechRs485Driver silly;
  silly.set_bus({}, true);
  silly.set_extended(true);
  const std::string odd = "02" + word(3650) + word(3000) + word(2800) + word(2731) + word(2731) + word(0) + word(0) + word(0) + word(0) + word(2731) + word(2731) + word(0);
  CHECK(run_cycle(silly, [&](const pylontech::Frame& rq) { return rq.cid2 == 0x42 ? reply(2, 0, "0001" + module_info(16, 3320, {250}, 0, 53100, 30000, 50000, 11)) : reply(2, 0, odd); }) == Rx::kDone);
  CHECK(!silly.out().system.valid && silly.out().modules[0].max_charge_a < 0);
}

static void answers_that_are_not_good() {
  PylontechRs485Driver d;
  const std::string analog = reply(2, 0, "0001" + module_info(15, 3300, {250}, 0, 50000, 10000, 50000, 5));
  std::vector<std::uint8_t> next;
  // noise before the frame; the question heard back; a frame that is longer than any reply; a late answer
  CHECK(d.begin().size() > 10);
  CHECK(feed::text(d, "garbage").rx == Rx::kMore);
  CHECK(feed::text(d, "~" + std::string(5000, 'A')).rx == Rx::kMore);
  CHECK(feed::text(d, "AAAA\r").rx == Rx::kMore);
  // the answer of somebody else on the bus
  CHECK(feed::text(d, reply(5, 0, "0001" + module_info(15, 3300, {250}, 0, 50000, 10000, 50000, 5))).rx == Rx::kMore);
  // a spoiled frame is a CRC fault of the values: the cycle is lost
  std::string spoiled = analog;
  spoiled[10] = spoiled[10] == '0' ? '1' : '0';
  feed::Heard h = feed::text(d, spoiled);
  CHECK(h.rx == Rx::kBad && std::string(d.error()) == "crc");
  // a refusal
  d.begin();
  h = feed::text(d, reply(2, 4, ""));
  CHECK(h.rx == Rx::kBad && std::string(d.error()) == "nak");
  // an INFO that does not fit the layout
  d.begin();
  h = feed::text(d, reply(2, 0, "0001"));
  CHECK(h.rx == Rx::kBad && std::string(d.error()) == "format");
  d.begin();
  h = feed::text(d, reply(2, 0, "0000"));
  CHECK(h.rx == Rx::kBad && std::string(d.error()) == "format");
  // a good one: the limits are asked next, and when they do not come the reading goes out
  d.begin();
  h = feed::text(d, analog);
  CHECK(h.rx == Rx::kNext && std::string(d.command()) == "RS485 charge limits (0x92)");
  CHECK(d.timeout(next) == Rx::kDone && d.out().modules.size() == 1);
  // after the end, a late answer and a late silence change nothing
  CHECK(feed::text(d, analog).rx == Rx::kMore);
  CHECK(d.timeout(next) == Rx::kDone);
  // silence on the values
  d.begin();
  CHECK(d.timeout(next) == Rx::kBad && std::string(d.error()) == "timeout");
}

static void the_further_questions_that_fail() {
  PylontechRs485Driver d;
  d.set_extended(true);
  const std::string one = "0001" + module_info(15, 3300, {250, 251}, 0, 50000, 10000, 50000, 5);
  int alarms_asked = 0;
  int mode = 0;   // 0: refused, 1: rubbish, 2: not answered, 3: good
  const Responder stack = [&](const pylontech::Frame& rq) -> std::string {
    switch (rq.cid2) {
      case 0x42: return reply(2, 0, one);
      case 0x92: return reply(2, 6, "");                    // refused: the readings go out without limits
      case 0x47: return reply(2, 0, "02FF");                 // too short
      case 0x51: return reply(2, 0, "02");                   // too short
      case 0x93: return reply(2, 0, "02" + text_bytes("", 16));   // an empty serial number
      case 0x44:
        ++alarms_asked;
        if (mode == 0) return reply(2, 3, "");
        if (mode == 1) return reply(2, 0, "0002FF");
        if (mode == 2) return std::string();
        return reply(2, 0, alarms_info({0}, {0}, 0));
    }
    return std::string();
  };
  CHECK(run_cycle(d, stack) == Rx::kDone);
  CHECK(!d.out().system.valid && d.replies().empty() && alarms_asked == 1 && d.out().modules[0].plate.chip == nullptr);
  mode = 1;
  CHECK(run_cycle(d, stack) == Rx::kDone && alarms_asked == 2);
  // two refusals in a row: it is not asked again, in this cycle or the next
  mode = 3;
  std::vector<std::string> asked;
  CHECK(run_cycle(d, stack, &asked) == Rx::kDone);
  CHECK(alarms_asked == 2 && !says(asked, "RS485 alarms (0x44)"));
  // an answer of an alarm for a module that is not there
  PylontechRs485Driver e;
  e.set_extended(true);
  CHECK(run_cycle(e, [&](const pylontech::Frame& rq) { return rq.cid2 == 0x42 ? reply(2, 0, one) : (rq.cid2 == 0x44 ? reply(2, 0, alarms_info({0}, {}, 0)) : std::string()); }) == Rx::kDone);
  CHECK(e.out().modules[0].voltage_state == "Normal" && e.out().modules[0].temperature_state == "Normal");
}

// Frames made of random text and random hexadecimal text, from a generator with a fixed seed: the driver never stops, and a cycle that ends gives modules in the limits.
static void fuzz_with_a_fixed_seed() {
  std::uint32_t state = 0x9E3779B9u;
  const auto next_byte = [&state]() {
    state ^= state << 13; state ^= state >> 17; state ^= state << 5;
    return static_cast<std::uint8_t>(state >> 7);
  };
  static const char kHex[] = "0123456789ABCDEF";
  PylontechRs485Driver d;
  d.set_extended(true);
  std::vector<std::uint8_t> next;
  int ended = 0;
  d.begin();
  for (int round = 0; round < 6000; ++round) {
    const std::size_t length = 2 + next_byte() % 150;
    std::string info;
    for (std::size_t i = 0; i < length; ++i) info += kHex[next_byte() % 16];
    // half of the frames begin like a real 0x42 answer so that the layouts are read deeper
    if (round % 2 == 0) info = "0001" + hex(1 + next_byte() % 20u, 2) + info;
    std::string frame = reply(2, round % 7 == 0 ? 1 : 0, info);
    if (round % 11 == 0) frame[frame.size() - 3] = 'x';
    for (const char c : frame) {
      const Rx rx = d.feed(static_cast<std::uint8_t>(c), next);
      if (rx == Rx::kDone) { ++ended; for (const pylontech::Module& m : d.out().modules) { CHECK(m.voltage_v >= 0 && m.voltage_v <= 1000 && m.cells_v.size() <= 32); } }
      if (rx == Rx::kDone || rx == Rx::kBad) d.begin();
    }
    if (round % 13 == 0 && d.timeout(next) != Rx::kNext) d.begin();
    CHECK(d.error() != nullptr);
  }
  CHECK(ended == 0);   // a good checksum over made-up content is never taken as an answer
  // good frames with random figures are read and held in the limits
  for (int round = 0; round < 300; ++round) {
    PylontechRs485Driver e;
    const int cells = 1 + next_byte() % 32;
    const std::string info = "0001" + module_info(cells, next_byte() * 40, {static_cast<int>(next_byte()) * 4 - 300}, static_cast<int>(next_byte()) * 100 - 12000, next_byte() * 300,
                                                  next_byte() * 100, 1 + next_byte() * 100, next_byte());
    const Rx rx = run_cycle(e, [&](const pylontech::Frame& rq) { return rq.cid2 == 0x42 ? reply(2, 0, info) : std::string(); });
    CHECK(rx == Rx::kDone || rx == Rx::kBad);
    if (rx == Rx::kDone) {
      const pylontech::Module& m = e.out().modules[0];
      CHECK(m.soc_percent >= -1 && m.soc_percent <= 100 && m.voltage_v >= 0 && m.voltage_v <= 1000);
    }
  }
}

int main() {
  the_reading_commands();
  master_with_everything();
  a_large_module();
  batteries_at_their_own_addresses();
  the_lite_profile();
  answers_that_are_not_good();
  the_further_questions_that_fail();
  fuzz_with_a_fixed_seed();
  FINISH("test_driver_pylontech_rs485");
}
