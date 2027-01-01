// ARMOR-NODE-SOLAR-HMI - the battery and inverter checker: the readers of each protocol, as drivers that take bytes and say what to ask next, and what each one read.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Most readers are the ones of the solar node, copied as they are (core/driver_*.hpp, core/pylontech.hpp, core/voltronic*.hpp). Three are written here because the node's poller does
// the work in its own code: the Pylontech console (a short list of reading commands), the Voltronic text protocols (three reading commands) and a Modbus inverter read from a
// register table. A driver touches no port and no clock; every byte it asks to send passes the gate (tester_gate.hpp) before it leaves.
// NOT VERIFIED ON A UNIT: the replies of the tests are made from the public documents.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "ant_bms.hpp"
#include "driver_bms.hpp"
#include "driver_modbus.hpp"
#include "driver_pylontech_rs485.hpp"
#include "driver_vedirect.hpp"
#include "modbus_table.hpp"
#include "tester_faults.hpp"
#include "tester_model.hpp"
#include "voltronic_pi18.hpp"

namespace armor::solarhmi::tester {

using Rx = drivers::Rx;

// ---- the console of a Pylontech battery --------------------------------------------------------------------------------------------------------------------

// `pwr` (the table of the modules), then for each module that is there: `bat <n>` (its cells), `info <n>` (its identity), `stat <n>` (its history and the learned capacity), `data event
// <newest>` (the newest entry of its event log) and `soh <n>` (the health of each cell). Only `pwr` is essential; the others are skipped when they are not answered. Never `login`.
class ConsoleDriver final : public drivers::Driver {
 public:
  static constexpr std::size_t kMostText = 16384, kMostModules = 16;
  bool inverter() const override { return false; }

  std::vector<std::uint8_t> begin() override {
    out_ = drivers::Out();
    error_ = "";
    modules_.clear();
    buffer_.clear();
    step_ = Step::kPwr;
    at_ = 0;
    command_ = "pwr";
    return text("\rpwr\r");
  }

  Rx feed(std::uint8_t byte, std::vector<std::uint8_t>& next) override {
    if (buffer_.size() >= kMostText) { buffer_.clear(); return bad("format"); }
    buffer_ += static_cast<char>(byte);
    if (byte != '>' || !pylontech::console_done(buffer_)) return Rx::kMore;
    const std::string answer = buffer_;
    buffer_.clear();
    return take(answer, next);
  }

  Rx timeout(std::vector<std::uint8_t>& next) override {
    buffer_.clear();
    if (step_ == Step::kPwr) return bad("timeout");
    return advance(next);
  }

 private:
  enum class Step { kPwr, kBat, kInfo, kStat, kEvent, kSoh };

  static std::vector<std::uint8_t> text(const std::string& s) { return std::vector<std::uint8_t>(s.begin(), s.end()); }
  pylontech::Module& module() { return modules_[at_]; }

  Rx take(const std::string& answer, std::vector<std::uint8_t>& next) {
    switch (step_) {
      case Step::kPwr:
        if (pylontech::parse_pwr(answer, modules_) == 0) return bad("format");
        if (modules_.size() > kMostModules) modules_.resize(kMostModules);
        at_ = 0;
        return first_module(next);
      case Step::kBat: {
        std::vector<double> cells;
        double remaining = -1;
        int balancing = 0;
        std::vector<int> balancing_cells;
        if (pylontech::parse_bat(answer, cells, &remaining, &balancing, &balancing_cells) > 0) {
          module().cells_v = cells;
          module().balancing = balancing;
          module().cells_balancing = balancing_cells;
          pylontech::parse_cell_flags(answer, module().cell_flags);
          if (remaining >= 0 && module().capacity_ah < 0) module().capacity_ah = remaining;
        }
        break;
      }
      case Step::kInfo:
      case Step::kStat:
        pylontech::parse_info(answer, module());
        break;
      case Step::kEvent:
        pylontech::parse_event(answer, module().last_event);
        break;
      case Step::kSoh:
        pylontech::parse_soh(answer, module());
        break;
    }
    return advance(next);
  }

  Rx first_module(std::vector<std::uint8_t>& next) {
    while (at_ < modules_.size() && !module().present) ++at_;
    if (at_ >= modules_.size()) return finish();
    return ask(Step::kBat, next);
  }

  Rx advance(std::vector<std::uint8_t>& next) {
    switch (step_) {
      case Step::kBat: return ask(Step::kInfo, next);
      case Step::kInfo: return ask(Step::kStat, next);
      case Step::kStat: {
        long long items = 0;
        for (const auto& c : module().counters) if (c.first == "data_items") items = c.second;
        if (items >= 1 && items <= 100000) return ask(Step::kEvent, next, static_cast<int>(items));
        return ask(Step::kSoh, next);
      }
      case Step::kEvent: return ask(Step::kSoh, next);
      default: {
        ++at_;
        return first_module(next);
      }
    }
  }

  Rx ask(Step step, std::vector<std::uint8_t>& next, int number = 0) {
    step_ = step;
    const std::string n = std::to_string(module().number);
    std::string line;
    switch (step) {
      case Step::kBat: line = "bat " + n; break;
      case Step::kInfo: line = "info " + n; break;
      case Step::kStat: line = "stat " + n; break;
      case Step::kEvent: line = "data event " + std::to_string(number); break;
      default: line = "soh " + n; break;
    }
    command_ = step == Step::kBat ? "bat" : step == Step::kInfo ? "info" : step == Step::kStat ? "stat" : step == Step::kEvent ? "data event" : "soh";
    buffer_.clear();
    next = text(line + "\r");
    return Rx::kNext;
  }

  Rx finish() {
    out_.modules.clear();
    for (const pylontech::Module& m : modules_) if (m.present) out_.modules.push_back(m);
    return out_.modules.empty() ? bad("format") : Rx::kDone;
  }

  Step step_ = Step::kPwr;
  std::size_t at_ = 0;
  std::string buffer_;
  std::vector<pylontech::Module> modules_;
};

// ---- Voltronic / Axpert / Easun / MPP Solar text protocols ------------------------------------------------------------------------------------------------

// PI30: QPIGS (the readings), QMOD (the mode), QPIWS (warnings and faults). PI18: GS, MOD, FWS. PI41 and PI00 ask the same three words (PI00 without a CRC); PI34 (a charge controller)
// only QPIGS; REVO QPIGS and QMOD, with its own reply check. PI30 MAX asks the three words of PI30 and then QPIGS2 (the
// second PV input, added to the PV power). PI17 asks GS, PS, MOD and WS with no CRC; its answers have the frames of PI18. Only the first question is essential. The readers are those of the solar node (core/voltronic*.hpp).
enum class VoltronicDialect : std::uint8_t { kPi30, kPi18, kPi41, kPi34, kPi00, kRevo, kPi30Max, kPi17 };

class VoltronicDriver final : public drivers::Driver {
 public:
  explicit VoltronicDriver(VoltronicDialect dialect) : dialect_(dialect) {}
  bool inverter() const override { return true; }

  std::vector<std::uint8_t> begin() override {
    out_ = drivers::Out();
    error_ = "";
    step_ = 0;
    framer30_ = voltronic::ReplyFramer();
    framer30_.set_revo(dialect_ == VoltronicDialect::kRevo);
    framer18_.clear();
    return ask();
  }

  Rx feed(std::uint8_t byte, std::vector<std::uint8_t>& next) override {
    std::vector<std::uint8_t> frame;
    std::string payload;
    if (dialect_ == VoltronicDialect::kPi18 || dialect_ == VoltronicDialect::kPi17) {
      if (!framer18_.feed(byte, frame)) return Rx::kMore;
      voltronic::pi18::Kind kind;
      if (!voltronic::pi18::parse_reply(frame.data(), frame.size(), kind, payload)) return step_ == 0 ? bad("crc") : advance(next);
      if (kind != voltronic::pi18::Kind::kData) return step_ == 0 ? bad("nak") : advance(next);
    } else {
      if (!framer30_.feed(byte, frame)) return Rx::kMore;
      const bool good = dialect_ == VoltronicDialect::kPi00   ? voltronic::parse_reply_plain(frame.data(), frame.size(), payload)
                        : dialect_ == VoltronicDialect::kRevo ? voltronic::parse_reply_revo(frame.data(), frame.size(), payload)
                                                              : voltronic::parse_reply(frame.data(), frame.size(), payload);
      if (!good) return step_ == 0 ? bad("crc") : advance(next);
      if (payload == "NAK") return step_ == 0 ? bad("nak") : advance(next);
    }
    const bool ok = take(payload);
    if (!ok && step_ == 0) return bad("format");
    return advance(next);
  }

  Rx timeout(std::vector<std::uint8_t>& next) override { return step_ == 0 ? bad("timeout") : advance(next); }

 private:
  bool take(const std::string& payload) {
    if (step_ == 0) {
      switch (dialect_) {
        case VoltronicDialect::kPi18: return voltronic::pi18::parse_gs(payload, out_.status);
        case VoltronicDialect::kPi41: return voltronic::parse_qpigs_pi41(payload, out_.status);
        case VoltronicDialect::kPi34: return voltronic::parse_qpigs_pi34(payload, out_.status);
        case VoltronicDialect::kPi00: return voltronic::parse_qpigs_pi00(payload, out_.status);
        case VoltronicDialect::kRevo: return voltronic::parse_qpigs_revo(payload, out_.status);
        case VoltronicDialect::kPi17: return voltronic::pi17::parse_gs(payload, out_.status);
        case VoltronicDialect::kPi30Max:
        case VoltronicDialect::kPi30: break;
      }
      return voltronic::parse_qpigs(payload, out_.status);
    }
    if (dialect_ == VoltronicDialect::kPi17) return take_pi17(payload);
    if (step_ == 3) {   // PI30 MAX: the second PV input
      voltronic::Pv2 pv2;
      if (!voltronic::parse_qpigs2(payload, pv2)) return false;
      out_.status.pv_w += pv2.power_w;
      out_.status.has_pv_w = true;
      return true;
    }
    if (step_ == 1) {
      if (dialect_ == VoltronicDialect::kPi18) return voltronic::pi18::parse_mod(payload, out_.mode);
      return dialect_ == VoltronicDialect::kPi00 ? voltronic::parse_qmod_pi00(payload, out_.mode) : voltronic::parse_qmod(payload, out_.mode);
    }
    const bool ok = dialect_ == VoltronicDialect::kPi18   ? voltronic::pi18::parse_fws(payload, out_.warnings)
                    : dialect_ == VoltronicDialect::kPi00 ? voltronic::parse_qpiws_pi00(payload, out_.warnings)
                                                          : voltronic::parse_qpiws(payload, out_.warnings);
    out_.warnings_known = ok;
    return ok;
  }
  // PI17 after GS: PS (completes the reading), MOD, WS.
  bool take_pi17(const std::string& payload) {
    if (step_ == 1) return voltronic::pi17::parse_ps(payload, out_.status);
    if (step_ == 2) return voltronic::pi17::parse_mod(payload, out_.mode);
    out_.warnings_known = voltronic::pi17::parse_ws(payload, out_.warnings);
    return out_.warnings_known;
  }
  int steps() const {
    return dialect_ == VoltronicDialect::kPi34 ? 1 : dialect_ == VoltronicDialect::kRevo ? 2 : dialect_ == VoltronicDialect::kPi30Max || dialect_ == VoltronicDialect::kPi17 ? 4 : 3;
  }
  std::vector<std::uint8_t> ask() {
    static const char* const k30[4] = {"QPIGS", "QMOD", "QPIWS", "QPIGS2"};
    static const char* const k17[4] = {"GS", "PS", "MOD", "WS"};
    static const char* const k18[3] = {"GS", "MOD", "FWS"};
    std::vector<std::uint8_t> bytes;
    if (dialect_ == VoltronicDialect::kPi18) {
      command_ = k18[step_];
      voltronic::pi18::build_command(command_, bytes);
    } else if (dialect_ == VoltronicDialect::kPi17) {
      command_ = k17[step_];
      voltronic::pi17::build_command(command_, bytes);
    } else {
      command_ = k30[step_];
      if (dialect_ == VoltronicDialect::kPi00) voltronic::build_plain_command(command_, bytes);
      else voltronic::build_command(command_, bytes);
    }
    return bytes;
  }
  Rx advance(std::vector<std::uint8_t>& next) {
    if (++step_ >= steps()) return Rx::kDone;
    next = ask();
    return Rx::kNext;
  }

  VoltronicDialect dialect_;
  int step_ = 0;
  voltronic::ReplyFramer framer30_;
  voltronic::pi18::ReplyFramer framer18_;
};

// ---- ANT-BMS --------------------------------------------------------------------------------------------------------------------------------------------

// One request, one whole frame back (the reader of the solar node, core/ant_bms.hpp, checked there against captured frames). A unit speaks the old or the new protocol: the first try
// asks in the old one, and each try that gets nothing turns to the other.
class AntDriver final : public drivers::Driver {
 public:
  bool inverter() const override { return false; }

  std::vector<std::uint8_t> begin() override {
    out_ = drivers::Out();
    error_ = "";
    framer_.clear();
    command_ = new_ ? "readings (new protocol)" : "readings (old protocol)";
    return ::armor::solar::ant::request(new_ ? ::armor::solar::ant::Protocol::kNew : ::armor::solar::ant::Protocol::kOld);
  }

  Rx feed(std::uint8_t byte, std::vector<std::uint8_t>&) override {
    std::vector<std::uint8_t> frame;
    ::armor::solar::ant::Protocol protocol = ::armor::solar::ant::Protocol::kOld;
    if (!framer_.feed(byte, frame, protocol)) return Rx::kMore;
    ::armor::solar::ant::Reading reading;
    const bool ok = protocol == ::armor::solar::ant::Protocol::kOld ? ::armor::solar::ant::decode_old(frame.data(), frame.size(), reading)
                                                                     : ::armor::solar::ant::decode_new(frame.data(), frame.size(), reading);
    if (!ok) { new_ = !new_; return bad("crc"); }
    out_.modules.assign(1, reading.module);
    return Rx::kDone;
  }

  Rx timeout(std::vector<std::uint8_t>&) override {
    new_ = !new_;
    return bad("timeout");
  }

 private:
  bool new_ = false;
  ::armor::solar::ant::Framer framer_;
};

// ---- an inverter read from a table of Modbus registers (function 0x03 or 0x04) --------------------------------------------------------------------------

// A register the table names. `offset` is added after the scale (a temperature sent as 1000 + tenths of a degree is scale 0.1, offset -100).
struct InverterField {
  std::uint16_t reg;
  drivers::RegisterType type;
  double scale;
  double offset;
  const char* name;   // grid_v, grid_hz, out_v, out_hz, out_w, pv_v, pv_w, battery_v, battery_percent, battery_a_charge, battery_a_discharge, temp_c, fault_word, state
};

// The community map of Deye / Sunsynk hybrid inverters (function 0x03, slave 1). NOT the maker's document and NOT verified on an inverter: kept as a table so that it can be corrected
// or replaced (Solis, Growatt and GoodWe maps are the same kind of table and are pending, see the design).
constexpr InverterField kDeyeSunsynk[] = {
    {63, drivers::RegisterType::kU16, 0.01, 0, "grid_hz"},      {90, drivers::RegisterType::kU16, 0.1, -100, "temp_c"},   {103, drivers::RegisterType::kU16, 1, 0, "fault_word"},
    {104, drivers::RegisterType::kU16, 1, 0, "fault_word"},     {105, drivers::RegisterType::kU16, 1, 0, "fault_word"},   {106, drivers::RegisterType::kU16, 1, 0, "fault_word"},
    {109, drivers::RegisterType::kU16, 0.1, 0, "pv_v"},         {150, drivers::RegisterType::kU16, 0.1, 0, "grid_v"},     {154, drivers::RegisterType::kU16, 0.1, 0, "out_v"},
    {175, drivers::RegisterType::kS16, 1, 0, "out_w"},          {183, drivers::RegisterType::kU16, 0.01, 0, "battery_v"}, {184, drivers::RegisterType::kU16, 1, 0, "battery_percent"},
    {186, drivers::RegisterType::kU16, 1, 0, "pv_w"},           {191, drivers::RegisterType::kS16, -0.01, 0, "battery_a_charge"},   // positive when discharging in the document: the sign is turned here
    {500, drivers::RegisterType::kU16, 1, 0, "state"},
};

// Growatt, Modbus RTU Protocol II of the maker (input registers, function 0x04, slave 1): grid-tie and storage hybrid models. Only the first group of input registers: the state, the
// PV power and voltage, the output (grid) power, the grid and the temperature. The off-grid SPF models have another map, which is not here. NOT VERIFIED on an inverter.
constexpr InverterField kGrowattII[] = {
    {0, drivers::RegisterType::kU16, 1, 0, "state_growatt"}, {1, drivers::RegisterType::kU32, 0.1, 0, "pv_w"},  {3, drivers::RegisterType::kU16, 0.1, 0, "pv_v"},
    {35, drivers::RegisterType::kU32, 0.1, 0, "out_w"},      {37, drivers::RegisterType::kU16, 0.01, 0, "grid_hz"}, {38, drivers::RegisterType::kU16, 0.1, 0, "grid_v"},
    {93, drivers::RegisterType::kU16, 0.1, 0, "temp_c"},
};

class TableInverterDriver final : public drivers::Driver {
 public:
  TableInverterDriver(const InverterField* fields, std::size_t count, std::uint8_t function = 0x03, std::uint8_t address = 1) : fields_(fields), count_(count), function_(function), address_(address) {
    std::vector<drivers::TableField> plain;
    for (std::size_t i = 0; i < count; ++i) plain.push_back({fields[i].reg, fields[i].type, 1.0, fields[i].name});
    blocks_ = drivers::plan_reads(plain.data(), plain.size(), 16, 0);
  }
  bool inverter() const override { return true; }

  static std::vector<std::uint8_t> request(std::uint8_t address, std::uint8_t function, std::uint16_t first, std::uint16_t count) {
    std::vector<std::uint8_t> out{address, function, static_cast<std::uint8_t>(first >> 8), static_cast<std::uint8_t>(first), static_cast<std::uint8_t>(count >> 8), static_cast<std::uint8_t>(count)};
    const std::uint16_t crc = drivers::crc16_modbus(out.data(), out.size());
    out.push_back(static_cast<std::uint8_t>(crc));
    out.push_back(static_cast<std::uint8_t>(crc >> 8));
    return out;
  }

  std::vector<std::uint8_t> begin() override {
    out_ = drivers::Out();
    error_ = "";
    at_ = 0;
    got_ = 0;
    length_ = 0;
    taken_.clear();
    fault_words_ = 0;
    return ask();
  }

  Rx feed(std::uint8_t byte, std::vector<std::uint8_t>& next) override {
    if (length_ == 0 && byte != address_) return Rx::kMore;
    if (length_ >= frame_.size()) { length_ = 0; return Rx::kMore; }
    frame_[length_++] = byte;
    if (length_ < 3) return Rx::kMore;
    const bool refusal = (frame_[1] & 0x80) != 0;
    if (!refusal && (frame_[1] != function_ || frame_[2] != blocks_[at_].count * 2)) { length_ = 0; return Rx::kMore; }
    const std::size_t whole = refusal ? 5 : 5u + frame_[2];
    if (length_ < whole) return Rx::kMore;
    length_ = 0;
    const std::uint16_t crc = drivers::crc16_modbus(frame_.data(), whole - 2);
    if (frame_[whole - 2] != static_cast<std::uint8_t>(crc) || frame_[whole - 1] != static_cast<std::uint8_t>(crc >> 8)) return bad("crc");
    if (refusal) return advance(next);   // a register this unit does not have: the block is left out
    std::vector<drivers::TableValue> values;
    std::vector<drivers::TableField> plain;
    for (std::size_t i = 0; i < count_; ++i) plain.push_back({fields_[i].reg, fields_[i].type, fields_[i].scale, fields_[i].name});
    if (!drivers::decode_block(blocks_[at_], frame_.data() + 3, frame_[2], plain.data(), plain.size(), values)) return bad("format");
    // the fields that lie in this block, in the order of the table, give their offsets back
    std::size_t v = 0;
    for (std::size_t i = 0; i < count_ && v < values.size(); ++i) {
      const InverterField& f = fields_[i];
      if (f.reg < blocks_[at_].first || static_cast<std::uint32_t>(f.reg) + drivers::width_of(f.type) > static_cast<std::uint32_t>(blocks_[at_].first) + blocks_[at_].count) continue;
      take(f, values[v++].value + f.offset);
    }
    ++got_;
    return advance(next);
  }

  Rx timeout(std::vector<std::uint8_t>& next) override { length_ = 0; return advance(next); }

 private:
  std::vector<std::uint8_t> ask() {
    length_ = 0;
    command_ = "registers of the table";
    return request(address_, function_, blocks_[at_].first, blocks_[at_].count);
  }
  Rx advance(std::vector<std::uint8_t>& next) {
    if (++at_ >= blocks_.size()) {
      if (got_ == 0) return bad("timeout");
      // the fault list is read only when the table has fault words and every one of them was answered: else that is told, never "no faults"
      std::size_t words = 0;
      for (std::size_t i = 0; i < count_; ++i) if (std::string_view(fields_[i].name) == "fault_word") ++words;
      out_.warnings_known = words > 0 && fault_words_ == words;
      // a figure the table has not, or whose registers did not answer, is not reported: never a zero
      static const char* const kFigures[] = {"grid_v", "grid_hz", "out_v", "out_hz", "out_w", "out_va", "load_percent", "pv_v", "pv_w", "battery_v", "battery_percent", "battery_a", "heatsink_c"};
      for (const char* figure : kFigures) {
        bool read = false;
        for (const std::string& name : taken_) read = read || name == figure || (name == "temp_c" && std::string_view(figure) == "heatsink_c") || (name == "battery_a_charge" && std::string_view(figure) == "battery_a");
        if (!read) out_.status.not_reported.push_back(figure);
      }
      return Rx::kDone;
    }
    next = ask();
    return Rx::kNext;
  }
  void take(const InverterField& f, double value) {
    const std::string_view name = f.name;
    taken_.emplace_back(name);
    if (name == "fault_word") ++fault_words_;
    voltronic::Status& s = out_.status;
    if (name == "grid_v") s.grid_v = value;
    else if (name == "grid_hz") s.grid_hz = value;
    else if (name == "out_v") s.out_v = value;
    else if (name == "out_w") s.out_w = value < 0 ? -value : value;
    else if (name == "pv_v") s.pv_v = value;
    else if (name == "pv_w") { s.pv_w += value; s.has_pv_w = true; }
    else if (name == "battery_v") s.battery_v = value;
    else if (name == "battery_percent") s.battery_percent = value;
    else if (name == "battery_a_charge") { s.battery_charge_a = value > 0 ? value : 0; s.battery_discharge_a = value < 0 ? -value : 0; }
    else if (name == "temp_c") s.heatsink_c = value;
    else if (name == "state") out_.mode = value == 4 ? 'F' : value == 0 ? 'S' : 0;
    else if (name == "state_growatt") out_.mode = value == 3 ? 'F' : value == 1 ? 'L' : value == 0 ? 'S' : 0;   // 0 waiting, 1 normal, 3 fault
    else if (name == "fault_word") {
      const unsigned word = static_cast<unsigned>(value);
      const unsigned base = (f.reg - 103u) * 16u;
      for (unsigned bit = 0; bit < 16; ++bit) if ((word >> bit) & 1u) out_.warnings.push_back("fault_bit_" + std::to_string(base + bit));
    }
  }

  const InverterField* fields_;
  std::size_t count_;
  std::uint8_t function_, address_;
  std::vector<drivers::TableBlock> blocks_;
  std::size_t at_ = 0, length_ = 0, got_ = 0, fault_words_ = 0;
  std::vector<std::string> taken_;
  std::array<std::uint8_t, 5 + 2 * 16> frame_{};
};

// ---- the battery pack system of Pylontech (host address): 0x61 analogue values and 0x62 alarm and protection status ---------------------------------------------------------
// The layouts are those of the public "Battery compatibility" guide (sections "Obtaining battery system operating analog information" and "Obtaining the alarm information status of
// the battery pack system"): both commands have an empty INFO and go to the host address (0x12 in the guide's examples); 9600 baud. The answer to 0x61 is 49 bytes: total voltage
// (mV), current (10 mA, signed), state of charge, average and maximum cycles, average and minimum health, highest and lowest cell voltage with their module, and the average, highest and
// lowest temperature (tenths of a kelvin) of the cells, of the MOSFETs and of the BMS, each with its module. A figure of the whole system, not of one module: the reading holds the two
// extremes of the cells as its cells.
class PylontechSystemDriver final : public drivers::Driver {
 public:
  static constexpr unsigned kVersion = 0x20, kHost = 0x12, kBattery = 0x46, kAnalog = 0x61, kAlarm = 0x62;
  static constexpr std::size_t kMostText = 1024;
  explicit PylontechSystemDriver(unsigned address = kHost) : address_(address) {}
  bool inverter() const override { return false; }

  std::vector<std::uint8_t> begin() override {
    out_ = drivers::Out();
    error_ = "";
    return ask(kAnalog, "system analogue values (0x61)");
  }

  Rx feed(std::uint8_t byte, std::vector<std::uint8_t>& next) override {
    if (byte == '~') text_.clear();
    else if (text_.empty()) return Rx::kMore;
    text_ += static_cast<char>(byte);
    if (byte != '\r') {
      if (text_.size() >= kMostText) text_.clear();
      return Rx::kMore;
    }
    const std::string whole = text_;
    text_.clear();
    if (whole == sent_) return Rx::kMore;   // our own request, heard back on the half-duplex line
    pylontech::Frame frame;
    if (!pylontech::parse_frame(whole, frame)) return step_ == kAlarm ? Rx::kDone : bad("crc");
    if (frame.cid1 != kBattery || frame.address != address_) return Rx::kMore;
    if (frame.cid2 != 0) return step_ == kAlarm ? Rx::kDone : bad("nak");
    if (step_ == kAnalog) {
      if (!take_analog(frame.info)) return bad("format");
      next = ask(kAlarm, "system alarm status (0x62)");
      return Rx::kNext;
    }
    return Rx::kDone;   // the four bytes of the alarm answer are read from what was heard (core/tester_faults.hpp)
  }

  // The alarm status is an extra: without it the reading goes out as it is, and says it has no fault list.
  Rx timeout(std::vector<std::uint8_t>&) override {
    text_.clear();
    return step_ == kAlarm ? Rx::kDone : bad("timeout");
  }

 private:
  std::vector<std::uint8_t> ask(unsigned command, const char* name) {
    step_ = command;
    command_ = name;
    text_.clear();
    sent_ = pylontech::build_frame(kVersion, address_, kBattery, command, "");
    return std::vector<std::uint8_t>(sent_.begin(), sent_.end());
  }

  bool take_analog(const std::string& info) {
    if (info.size() != 98) return false;
    pylontech::detail::HexReader in(info);
    const auto u16 = [&] { return static_cast<int>(in.take(4)); };
    const auto s16 = [&] { return static_cast<int>(in.signed16()); };
    const auto kelvin = [&] { return (u16() - 2731) / 10.0; };
    pylontech::Module m;
    m.voltage_v = u16() / 1000.0;
    m.current_a = s16() / 100.0;
    m.soc_percent = static_cast<int>(in.take(2));
    in.take(4);   // average cycles
    m.cycles = u16();   // the maximum
    in.take(2);   // average health
    m.health_percent = static_cast<int>(in.take(2));   // the minimum
    const double cell_max = u16() / 1000.0;
    in.take(4);
    const double cell_min = u16() / 1000.0;
    in.take(4);
    m.cells_v = {cell_min, cell_max};
    const double cells_avg = kelvin();
    const double cells_max = kelvin();
    in.take(4);
    const double cells_min = kelvin();
    in.take(4);
    m.temperatures_c = {cells_min, cells_avg, cells_max};
    kelvin(); kelvin(); in.take(4); kelvin(); in.take(4);   // the MOSFETs: average, highest (and its module), lowest (and its module)
    kelvin(); kelvin(); in.take(4); kelvin(); in.take(4);   // the BMS
    if (!in.done()) return false;
    m.base_state = m.current_a > 0.5 ? "Charge" : m.current_a < -0.5 ? "Dischg" : "Idle";
    drivers::detail::finish_module(m);
    out_.modules.assign(1, m);
    return true;
  }

  unsigned address_, step_ = kAnalog;
  std::string text_, sent_;
};

// ---- Pylontech RS485 with the alarm information of the master module ------------------------------------------------------------------------------------
// The reader of the solar node (0x42 analogue values, 0x92 limits), then one more reading question, 0x44 of the maker's V3.3 document: the INFO is the command value, which must be
// the same as the address (the master is 2, or the address the person chose). An extra: without an answer the reading goes out and says it has no fault list. A Dyness B4850 or B3
// (`values_and_parameters_only`) is asked only 0x42 and 0x47, as the node's "dyness" profile: no 0x44 after it.
class PylontechRs485AlarmDriver final : public drivers::Driver {
 public:
  explicit PylontechRs485AlarmDriver(unsigned address = 2, bool values_and_parameters_only = false) : address_(address == 0 ? 2 : address), lite_(values_and_parameters_only) {
    inner_.set_bus({static_cast<int>(address_)}, lite_);
  }
  bool inverter() const override { return false; }

  std::vector<std::uint8_t> begin() override {
    out_ = drivers::Out();
    error_ = "";
    alarm_ = false;
    text_.clear();
    const std::vector<std::uint8_t> first = inner_.begin();
    command_ = inner_.command();
    return first;
  }

  Rx feed(std::uint8_t byte, std::vector<std::uint8_t>& next) override {
    if (!alarm_) return after(inner_.feed(byte, next), next);
    if (byte == '~') text_.clear();
    else if (text_.empty()) return Rx::kMore;
    text_ += static_cast<char>(byte);
    if (byte != '\r') {
      if (text_.size() >= 512) text_.clear();
      return Rx::kMore;
    }
    if (text_ == sent_) { text_.clear(); return Rx::kMore; }
    return Rx::kDone;
  }

  Rx timeout(std::vector<std::uint8_t>& next) override { return alarm_ ? Rx::kDone : after(inner_.timeout(next), next); }

 private:
  Rx after(Rx result, std::vector<std::uint8_t>& next) {
    if (result == Rx::kNext) command_ = inner_.command();
    if (result == Rx::kBad) return bad(inner_.error());
    if (result != Rx::kDone) return result;
    out_ = inner_.out();
    if (lite_) return Rx::kDone;
    alarm_ = true;
    command_ = "RS485 alarm information (0x44)";
    sent_ = pylontech::build_frame(0x20, address_, 0x46, 0x44, pylontech::hex(address_ & 0xFF, 2));
    next.assign(sent_.begin(), sent_.end());
    return Rx::kNext;
  }

  drivers::PylontechRs485Driver inner_;
  unsigned address_;
  bool lite_;
  bool alarm_ = false;
  std::string text_, sent_;
};

// ---- the driver of a protocol ------------------------------------------------------------------------------------------------------------------------

// `address` 0: the usual one of the reader (usual_address).
inline std::unique_ptr<drivers::Driver> make_driver(std::string_view key, std::uint8_t address = 0) {
  if (address == 0) address = usual_address(key);
  if (key == "pylontech-console") return std::make_unique<ConsoleDriver>();
  if (key == "pylontech-rs485") return std::make_unique<PylontechRs485AlarmDriver>(address, false);
  if (key == "dyness") return std::make_unique<PylontechRs485AlarmDriver>(address, true);
  if (key == "pylontech-system") return std::make_unique<PylontechSystemDriver>();
  if (key == "daly" || key == "daly-rs485") return std::make_unique<drivers::DalyDriver>();
  if (key == "jbd") return std::make_unique<drivers::JbdDriver>();
  if (key == "jk") return std::make_unique<drivers::JkDriver>();
  if (key == "ant") return std::make_unique<AntDriver>();
  if (key == "voltronic-pi30") return std::make_unique<VoltronicDriver>(VoltronicDialect::kPi30);
  if (key == "voltronic-pi18") return std::make_unique<VoltronicDriver>(VoltronicDialect::kPi18);
  if (key == "voltronic-pi41") return std::make_unique<VoltronicDriver>(VoltronicDialect::kPi41);
  if (key == "voltronic-pi34") return std::make_unique<VoltronicDriver>(VoltronicDialect::kPi34);
  if (key == "voltronic-pi00") return std::make_unique<VoltronicDriver>(VoltronicDialect::kPi00);
  if (key == "voltronic-revo") return std::make_unique<VoltronicDriver>(VoltronicDialect::kRevo);
  if (key == "voltronic-pi30max") return std::make_unique<VoltronicDriver>(VoltronicDialect::kPi30Max);
  if (key == "voltronic-pi17") return std::make_unique<VoltronicDriver>(VoltronicDialect::kPi17);
  if (key == "modbus-growatt") return std::make_unique<TableInverterDriver>(kGrowattII, sizeof kGrowattII / sizeof kGrowattII[0], 0x04, address);
  if (key == "modbus-srne-mppt") return std::make_unique<drivers::ModbusDriver>(drivers::ModbusMap::kSrneMppt, address);
  if (key == "vedirect-mppt") return std::make_unique<drivers::VedirectDriver>(drivers::VedirectUse::kCharger);
  if (key == "modbus-smg2") return std::make_unique<drivers::ModbusDriver>(drivers::ModbusMap::kSmg2, address);
  if (key == "modbus-srne") return std::make_unique<drivers::ModbusDriver>(drivers::ModbusMap::kSrneHybrid, address);
  if (key == "modbus-table") return std::make_unique<TableInverterDriver>(kDeyeSunsynk, sizeof kDeyeSunsynk / sizeof kDeyeSunsynk[0], 0x03, address);
  if (key == "vedirect-monitor") return std::make_unique<drivers::VedirectDriver>(drivers::VedirectUse::kMonitor);
  if (key == "vedirect-inverter") return std::make_unique<drivers::VedirectDriver>(drivers::VedirectUse::kInverter);
  return nullptr;
}

// ---- what a finished cycle becomes ---------------------------------------------------------------------------------------------------------------------

inline InverterReading inverter_from(const drivers::Out& out, const char* protocol_key) {
  InverterReading r;
  const voltronic::Status& s = out.status;
  r.protocol = protocol_key;
  r.valid = true;
  r.mode = out.mode == 0 ? "" : voltronic::mode_name(out.mode);
  if (r.mode == "unknown") r.mode.clear();
  r.grid_v = s.grid_v; r.grid_hz = s.grid_hz; r.out_v = s.out_v; r.out_hz = s.out_hz; r.out_w = s.out_w; r.out_va = s.out_va;
  r.load_percent = s.load_percent; r.bus_v = s.bus_v;
  r.pv_v = s.pv_v; r.pv_w = s.has_pv_w ? s.pv_w : kUnknown;
  r.battery_v = s.battery_v; r.battery_a = s.battery_a(); r.battery_percent = static_cast<int>(s.battery_percent);
  r.temp_c = s.heatsink_c;
  for (const std::string& w : out.warnings) faults::inverter_word(w, r.faults);
  if (out.mode == 'F') add_fault(r.faults, "inverter_fault", Severity::kFault, "mode: fault");
  r.faults_read = out.warnings_known;
  // what a protocol does not give stays unknown, never a zero
  for (const char* name : s.not_reported) {
    const std::string_view figure = name;
    if (figure == "grid_v") r.grid_v = kUnknown;
    else if (figure == "grid_hz") r.grid_hz = kUnknown;
    else if (figure == "out_v") r.out_v = kUnknown;
    else if (figure == "out_hz") r.out_hz = kUnknown;
    else if (figure == "out_w") r.out_w = kUnknown;
    else if (figure == "out_va") r.out_va = kUnknown;
    else if (figure == "load_percent") r.load_percent = kUnknown;
    else if (figure == "pv_v") r.pv_v = kUnknown;
    else if (figure == "pv_w") r.pv_w = kUnknown;
    else if (figure == "battery_v") r.battery_v = kUnknown;
    else if (figure == "battery_a") r.battery_a = kUnknown;
    else if (figure == "battery_percent") r.battery_percent = -1;
    else if (figure == "heatsink_c") r.temp_c = kUnknown;
  }
  const std::string_view key = protocol_key;
  if (key == "voltronic-pi17" || key == "modbus-table" || key == "voltronic-pi34") r.bus_v = kUnknown;
  if (key == "modbus-growatt") {
    r.out_v = r.out_hz = r.out_va = r.load_percent = r.bus_v = r.battery_v = r.battery_a = kUnknown;
    r.battery_percent = -1;
  }
  return r;
}

// One reading per module. `rx` is every byte received in the cycle (the fault words of Daly, JBD and JK are read from it).
inline std::vector<BatteryReading> batteries_from(const drivers::Out& out, const char* protocol_key, const std::vector<std::uint8_t>& rx) {
  std::vector<BatteryReading> list;
  for (const pylontech::Module& m : out.modules) list.push_back(battery_from(m, protocol_key));
  if (list.empty()) return list;
  const std::string key = protocol_key;
  if (key == "pylontech-console") {
    for (std::size_t i = 0; i < list.size(); ++i) {
      faults::console_module(out.modules[i], list[i]);
      // `info` gives the rated capacity (the Specification line) and `stat` what the module has learned of it, in percent: that is the health of the module
      const pylontech::Module& m = out.modules[i];
      list[i].rated_ah = m.full_capacity_ah;
      list[i].full_ah = m.health_percent >= 0 && m.full_capacity_ah > 0 ? m.full_capacity_ah * m.health_percent / 100.0 : -1;
      list[i].soh_percent = -1;
    }
  } else if (key == "ant") {
    // the status codes of the two MOSFETs: 1 is on; a protection is told by the reader (core/ant_bms.hpp)
    const pylontech::Module& m = out.modules[0];
    list[0].charge_mos = m.charge_mos == 1 ? 1 : 0;
    list[0].discharge_mos = m.discharge_mos == 1 ? 1 : 0;
    if (m.protecting) add_fault(list[0].faults, "other", Severity::kFault, "MOSFET status " + std::to_string(m.charge_mos) + " / " + std::to_string(m.discharge_mos));
    list[0].faults_read = true;
  } else if (key == "pylontech-rs485") {
    faults::scan_pylontech_alarm(rx, list[0]);
  } else if (key == "pylontech-system") {
    faults::scan_pylontech_system(rx, list[0]);
  } else if (key == "daly" || key == "daly-rs485") {
    faults::scan_daly(rx, list[0]);
  } else if (key == "jbd") {
    faults::scan_jbd(rx, list[0]);
  } else if (key == "jk") {
    faults::scan_jk(rx, list[0]);
  }
  list[0].modules = static_cast<int>(list.size());
  return list;
}

}  // namespace armor::solarhmi::tester
