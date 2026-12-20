// ARMOR-NODE-SOLAR-HMI - the battery and inverter checker: the frames of a battery on a CAN bus that talks the Pylontech protocol (also spoken by many low-voltage packs of other makers).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// LISTEN ONLY: the checker never queues a frame to send (the controller of the board is started in listen-only mode, so it does not even acknowledge a frame, and with no transmit queue; the
// setting can.ack, off by default, starts it in normal mode only to acknowledge what it hears). The frames a battery broadcasts, 11-bit
// identifiers, 500 kbit/s, data little-endian, as in the "Pylontech low voltage CAN protocol" public document:
//   0x351 charge voltage limit (0.1 V), charge current limit (0.1 A), discharge current limit (0.1 A), discharge voltage limit (0.1 V)
//   0x355 state of charge (%), state of health (%)
//   0x356 voltage (0.01 V), current (0.1 A, signed), temperature (0.1 C, signed)
//   0x359 protection bytes 0 and 1, alarm bytes 2 and 3, number of modules, "PN"
//   0x35C request flags (charge enable, discharge enable, force charge, full charge)      0x35E the name of the maker, 8 characters
// A battery that waits for the keep-alive frame of an inverter (0x305) before it talks stays silent: reading it needs a transmitter and is NOT done here.
// NOT VERIFIED ON A BATTERY: the frames of the tests are made from the document.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

#include "tester_model.hpp"

namespace armor::solarhmi::tester {

struct CanFrame {
  std::uint32_t id = 0;
  std::uint8_t length = 0;
  std::uint8_t data[8] = {0, 0, 0, 0, 0, 0, 0, 0};
  bool extended = false;
  bool remote = false;
};

class PylontechCan {
 public:
  // Takes one frame. Frames of other identifiers (or extended, or remote ones) are ignored.
  void take(const CanFrame& f) {
    if (f.extended || f.remote) return;
    const auto u16 = [&](int at) { return static_cast<int>(f.data[at] | (f.data[at + 1] << 8)); };
    const auto s16 = [&](int at) { return static_cast<int>(static_cast<std::int16_t>(f.data[at] | (f.data[at + 1] << 8))); };
    if (f.id == 0x351 && f.length >= 8) {
      charge_v_limit_ = u16(0) * 0.1; charge_a_limit_ = s16(2) * 0.1; discharge_a_limit_ = s16(4) * 0.1; discharge_v_limit_ = u16(6) * 0.1;
      seen_ |= 1;
    } else if (f.id == 0x355 && f.length >= 4) {
      soc_ = u16(0); soh_ = u16(2);
      seen_ |= 2;
    } else if (f.id == 0x356 && f.length >= 6) {
      voltage_ = u16(0) * 0.01; current_ = s16(2) * 0.1; temperature_ = s16(4) * 0.1;
      seen_ |= 4;
    } else if (f.id == 0x359 && f.length >= 7) {
      for (int i = 0; i < 4; ++i) flags_[i] = f.data[i];
      modules_ = f.data[4];
      seen_ |= 8;
    } else if (f.id == 0x35C && f.length >= 1) {
      charge_enable_ = (f.data[0] & 0x80) != 0; discharge_enable_ = (f.data[0] & 0x40) != 0; force_charge_ = (f.data[0] & 0x30) != 0; full_charge_ = (f.data[0] & 0x08) != 0;
      seen_ |= 16;
    } else if (f.id == 0x35E && f.length >= 8) {
      maker_.clear();
      for (int i = 0; i < 8; ++i) if (f.data[i] >= 0x20 && f.data[i] < 0x7F) maker_ += static_cast<char>(f.data[i]);
      while (!maker_.empty() && maker_.back() == ' ') maker_.pop_back();
      seen_ |= 32;
    }
  }
  // Enough to judge: the voltage, the state of charge and the limits. The protection frame is wanted but a battery that does not send it is still read (its faults are then unknown).
  bool complete() const { return (seen_ & 7) == 7; }
  bool has_flags() const { return (seen_ & 8) != 0; }

  BatteryReading reading() const {
    BatteryReading r;
    r.protocol = "pylontech-can";
    r.valid = (seen_ & 6) == 6;
    if (!r.valid) return r;
    r.model = maker_;
    r.pack_v = voltage_;
    r.current_a = current_;
    r.soc_percent = soc_ <= 100 ? soc_ : -1;
    r.soh_percent = soh_ <= 100 ? soh_ : -1;
    r.temps_c.push_back(temperature_);
    r.modules = modules_ > 0 ? modules_ : 1;
    r.charge_mos = (seen_ & 16) ? (charge_enable_ ? 1 : 0) : -1;
    r.discharge_mos = (seen_ & 16) ? (discharge_enable_ ? 1 : 0) : -1;
    if (has_flags()) {
      r.faults_read = true;
      const auto on = [&](int byte, int bit) { return (flags_[byte] >> bit) & 1; };
      // protection (bytes 0 and 1): the battery has opened its circuit; alarm (bytes 2 and 3): a limit is near
      for (int level = 0; level < 2; ++level) {
        const int b0 = level * 2, b1 = level * 2 + 1;
        const Severity s = level == 0 ? Severity::kFault : Severity::kAlarm;
        if (on(b0, 1)) add_fault(r.faults, "pack_over_voltage", s, level == 0 ? "protect: high voltage" : "alarm: high voltage");
        if (on(b0, 2)) add_fault(r.faults, "pack_under_voltage", s, level == 0 ? "protect: low voltage" : "alarm: low voltage");
        if (on(b0, 3)) add_fault(r.faults, "charge_over_temp", s, level == 0 ? "protect: high temperature" : "alarm: high temperature");
        if (on(b0, 4)) add_fault(r.faults, "charge_under_temp", s, level == 0 ? "protect: low temperature" : "alarm: low temperature");
        if (on(b0, 7)) add_fault(r.faults, "discharge_over_current", s, level == 0 ? "protect: discharge over current" : "alarm: discharge high current");
        if (on(b1, 0)) add_fault(r.faults, "charge_over_current", s, level == 0 ? "protect: charge over current" : "alarm: charge high current");
        if (on(b1, 3)) add_fault(r.faults, level == 0 ? "other" : "comm_fault", s, level == 0 ? "protect: system error" : "alarm: internal communication");
      }
    }
    return r;
  }

  double charge_v_limit() const { return charge_v_limit_; }
  double charge_a_limit() const { return charge_a_limit_; }

 private:
  unsigned seen_ = 0;
  double charge_v_limit_ = 0, charge_a_limit_ = 0, discharge_a_limit_ = 0, discharge_v_limit_ = 0;
  int soc_ = 0, soh_ = 0, modules_ = 0;
  double voltage_ = 0, current_ = 0, temperature_ = 0;
  std::uint8_t flags_[4] = {0, 0, 0, 0};
  bool charge_enable_ = false, discharge_enable_ = false, force_charge_ = false, full_charge_ = false;
  std::string maker_;
};

}  // namespace armor::solarhmi::tester
