// ARMOR-NODE-SOLAR-HMI - the battery and inverter checker: the fault, alarm and protection words of the units, put in the catalogue of tester_model.hpp.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The drivers copied from the solar node keep a fault word of a unit only as "something is wrong"; the checker wants to say what. These functions read the bytes a unit sent (kept by
// the session) once more for the fault words, and map the words of the others. The bit layouts are those of the makers' public documents (Daly UART/RS485 protocol, the JBD
// document, the JK RS485 document) and are NOT verified against a unit.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "tester_model.hpp"

namespace armor::solarhmi::tester::faults {

// ---- Daly 0x98: seven bytes of two-level flags ---------------------------------------------------------------------------------------------

struct Bit { const char* key; bool level_two_is_fault; const char* raw; };

inline void daly_word(const std::uint8_t* d, std::vector<Fault>& out) {
  // byte, bit, key, raw name. Level one is a warning, level two a protection (a fault).
  struct Pair { std::uint8_t byte, bit; const char* key; const char* raw; };
  static const Pair kLevels[] = {
      {0, 0, "cell_over_voltage", "cell volt high"}, {0, 2, "cell_under_voltage", "cell volt low"}, {0, 4, "pack_over_voltage", "sum volt high"}, {0, 6, "pack_under_voltage", "sum volt low"},
      {1, 0, "charge_over_temp", "chg temp high"}, {1, 2, "charge_under_temp", "chg temp low"}, {1, 4, "discharge_over_temp", "dischg temp high"},
      {1, 6, "discharge_under_temp", "dischg temp low"}, {2, 0, "charge_over_current", "chg overcurrent"}, {2, 2, "discharge_over_current", "dischg overcurrent"},
      {2, 4, "other", "soc high"}, {2, 6, "soc_low", "soc low"}, {3, 0, "cell_diff_high", "diff volt"}, {3, 2, "other", "diff temp"}};
  for (const Pair& p : kLevels) {
    const bool one = (d[p.byte] >> p.bit) & 1, two = (d[p.byte] >> (p.bit + 1)) & 1;
    if (two) add_fault(out, p.key, Severity::kFault, p.raw);
    else if (one) add_fault(out, p.key, Severity::kWarning, p.raw);
  }
  static const Pair kSingles[] = {
      {4, 0, "mos_over_temp", "chg mos temp high"}, {4, 1, "mos_over_temp", "dischg mos temp high"}, {4, 2, "sensor_fault", "chg mos sensor"}, {4, 3, "sensor_fault", "dischg mos sensor"},
      {4, 4, "mos_fault", "chg mos adhesion"}, {4, 5, "mos_fault", "dischg mos adhesion"}, {4, 6, "mos_fault", "chg mos breaker"}, {4, 7, "mos_fault", "dischg mos breaker"},
      {5, 0, "afe_fault", "afe"}, {5, 1, "afe_fault", "cell drop off"}, {5, 2, "sensor_fault", "temp sensor"}, {5, 3, "eeprom_fault", "eeprom"}, {5, 4, "other", "rtc"},
      {5, 5, "other", "precharge"}, {5, 6, "comm_fault", "vehicle comm"}, {5, 7, "comm_fault", "intranet comm"}, {6, 0, "current_sensor", "current module"},
      {6, 1, "pack_over_voltage", "main voltage detection"}, {6, 2, "short_circuit", "short circuit"}, {6, 3, "other", "low voltage no charging"}};
  for (const Pair& p : kSingles) if ((d[p.byte] >> p.bit) & 1) add_fault(out, p.key, Severity::kFault, p.raw);
}

// The frames A5 01 98 08 <7 bytes> <0> <sum> in what was received: the last good one is taken. True when one was found.
inline bool scan_daly(const std::vector<std::uint8_t>& rx, BatteryReading& r) {
  bool found = false;
  for (std::size_t i = 0; i + 13 <= rx.size(); ++i) {
    if (rx[i] != 0xA5 || rx[i + 1] == 0x40 || (rx[i + 2] != 0x98 && rx[i + 2] != 0x94) || rx[i + 3] != 8) continue;
    unsigned sum = 0;
    for (std::size_t k = 0; k < 12; ++k) sum += rx[i + k];
    if (static_cast<std::uint8_t>(sum) != rx[i + 12]) continue;
    if (rx[i + 2] == 0x94) { r.cycles = (rx[i + 9] << 8) | rx[i + 10]; continue; }   // the count of cycles is the end of the "status" frame
    std::vector<Fault> list;
    daly_word(&rx[i + 4], list);
    r.faults = list;
    found = true;
  }
  r.faults_read = r.faults_read || found;
  return found;
}

// ---- JBD: the protection word of the basic information (0x03), bit by bit ------------------------------------------------------------------

inline void jbd_word(std::uint16_t word, std::vector<Fault>& out) {
  static const Bit kBits[13] = {{"cell_over_voltage", true, "cell over voltage"}, {"cell_under_voltage", true, "cell under voltage"}, {"pack_over_voltage", true, "pack over voltage"},
                                {"pack_under_voltage", true, "pack under voltage"}, {"charge_over_temp", true, "charge over temperature"}, {"charge_under_temp", true, "charge under temperature"},
                                {"discharge_over_temp", true, "discharge over temperature"}, {"discharge_under_temp", true, "discharge under temperature"},
                                {"charge_over_current", true, "charge over current"}, {"discharge_over_current", true, "discharge over current"}, {"short_circuit", true, "short circuit"},
                                {"afe_fault", true, "front-end IC error"}, {"mos_fault", true, "MOS locked by software"}};
  for (int bit = 0; bit < 13; ++bit) if ((word >> bit) & 1) add_fault(out, kBits[bit].key, Severity::kFault, kBits[bit].raw);
}

inline bool scan_jbd(const std::vector<std::uint8_t>& rx, BatteryReading& r) {
  bool found = false;
  for (std::size_t i = 0; i + 7 <= rx.size(); ++i) {
    if (rx[i] != 0xDD || rx[i + 1] != 0x03 || rx[i + 2] != 0) continue;
    const std::size_t n = rx[i + 3];
    if (n < 20 || i + 7 + n > rx.size() || rx[i + 6 + n] != 0x77) continue;
    unsigned sum = 0;
    for (std::size_t k = i + 2; k < i + 4 + n; ++k) sum += rx[k];
    const std::uint16_t want = static_cast<std::uint16_t>(0x10000u - sum);
    if (want != static_cast<std::uint16_t>((rx[i + 4 + n] << 8) | rx[i + 5 + n])) continue;
    std::vector<Fault> list;
    jbd_word(static_cast<std::uint16_t>((rx[i + 4 + 16] << 8) | rx[i + 4 + 17]), list);
    r.faults = list;
    found = true;
  }
  r.faults_read = r.faults_read || found;
  return found;
}

// ---- JK: the warning word (identifier 0x8B) ---------------------------------------------------------------------------------------------------

inline void jk_word(std::uint16_t word, std::vector<Fault>& out) {
  static const Bit kBits[14] = {{"soc_low", false, "low capacity"}, {"mos_over_temp", false, "MOS over temperature"}, {"pack_over_voltage", false, "charge over voltage"},
                                {"pack_under_voltage", false, "discharge under voltage"}, {"discharge_over_temp", false, "battery over temperature"}, {"charge_over_current", false, "charge over current"},
                                {"discharge_over_current", false, "discharge over current"}, {"cell_diff_high", false, "cell voltage difference"}, {"over_temperature", false, "box over temperature"},
                                {"charge_under_temp", false, "battery low temperature"}, {"cell_over_voltage", false, "cell over voltage"}, {"cell_under_voltage", false, "cell under voltage"},
                                {"other", false, "309_A protection"}, {"other", false, "309_B protection"}};
  for (int bit = 0; bit < 14; ++bit) if ((word >> bit) & 1) add_fault(out, kBits[bit].key, Severity::kAlarm, kBits[bit].raw);
}

// The list of identified data of a JK frame (4E 57 ... 68): the warning word is the identifier 0x8B. Uses the sizes of the solar node's reader.
inline bool scan_jk(const std::vector<std::uint8_t>& rx, BatteryReading& r) {
  bool found = false;
  for (std::size_t s = 0; s + 20 <= rx.size(); ++s) {
    if (rx[s] != 0x4E || rx[s + 1] != 0x57) continue;
    const std::size_t whole = static_cast<std::size_t>((rx[s + 2] << 8) | rx[s + 3]) + 2;
    if (whole < 20 || whole > 400 || s + whole > rx.size()) continue;
    const std::uint8_t* f = &rx[s];
    if (f[whole - 5] != 0x68 || f[10] == 0x00) continue;
    unsigned sum = 0;
    for (std::size_t i = 0; i + 4 < whole; ++i) sum += f[i];
    if (static_cast<std::uint16_t>(sum) != static_cast<std::uint16_t>((f[whole - 2] << 8) | f[whole - 1])) continue;
    std::size_t at = 11;
    const std::size_t end = whole - 9;
    while (at < end) {
      const std::uint8_t id = f[at++];
      if (id == 0x79) { if (at >= end) break; at += 1 + f[at]; continue; }
      const std::size_t size = drivers::jk::size_of(id);
      if (size == 0 || at + size > end) break;
      if (id == 0x8B) {
        std::vector<Fault> list;
        jk_word(static_cast<std::uint16_t>((f[at] << 8) | f[at + 1]), list);
        r.faults = list;
        found = true;
      }
      at += size;
    }
  }
  r.faults_read = r.faults_read || found;
  return found;
}

// ---- Pylontech console: the state words of `pwr` and `bat`, the fault code of the module's sheet, the log and the counters of `stat` -------

inline Severity word_severity(const std::string& w) {
  if (w == "High" || w == "Low") return Severity::kWarning;
  return Severity::kFault;
}

inline void console_module(const pylontech::Module& m, BatteryReading& r) {
  const auto word = [&](const std::string& w, const char* high_key, const char* low_key, const char* other_key) {
    if (!pylontech::state_alarms(w, false) && w != "High" && w != "Low") return;
    if (w == "Normal" || w == "Idle" || w.empty()) return;
    const bool high = w.find("High") != std::string::npos || w.find("Over") != std::string::npos || w == "OV" || w == "HV";
    const bool low = w.find("Low") != std::string::npos || w.find("Under") != std::string::npos || w == "UV" || w == "LV";
    add_fault(r.faults, high ? high_key : low ? low_key : other_key, word_severity(w), w);
  };
  const bool charging = m.current_a > 0;
  word(m.voltage_state, "pack_over_voltage", "pack_under_voltage", "other");
  word(m.current_state, charging ? "charge_over_current" : "discharge_over_current", charging ? "charge_over_current" : "discharge_over_current", "other");
  word(m.temperature_state, "charge_over_temp", "charge_under_temp", "over_temperature");
  word(m.cell_voltage_state, "cell_over_voltage", "cell_under_voltage", "other");
  word(m.cell_temperature_state, "charge_over_temp", "charge_under_temp", "over_temperature");
  word(m.mosfet_temperature_state, "mos_over_temp", "mos_over_temp", "mos_fault");
  if (!m.system_alarm_state.empty() && pylontech::state_alarms(m.system_alarm_state, true)) add_fault(r.faults, "other", Severity::kAlarm, m.system_alarm_state);
  if (m.base_state == "SysError") add_fault(r.faults, "other", Severity::kFault, "SysError");
  else if (m.base_state == "Protect" || m.base_state == "Alarm") add_fault(r.faults, "other", Severity::kAlarm, m.base_state);
  if (!m.fault_code.empty()) add_fault(r.faults, "other", Severity::kFault, m.fault_code);
  for (const pylontech::CellFlag& f : m.cell_flags) add_fault(r.faults, f.word == "High" ? "cell_over_voltage" : f.word == "Low" ? "cell_under_voltage" : "other", word_severity(f.word), std::string("cell ") + std::to_string(f.cell + 1) + " " + f.column + " " + f.word);
  if (!m.cells_unread.empty()) add_fault(r.faults, "sensor_fault", Severity::kFault, "cell read 0 V");
  if (!m.soh_abnormal.empty()) add_fault(r.faults, "other", Severity::kWarning, "cell health (soh) abnormal: " + std::to_string(m.soh_abnormal.size()) + " cells");
  if (m.last_event.valid) {
    r.fault_log = m.last_event.time + " " + m.last_event.base_state + " " + m.last_event.power_events + " " + m.last_event.battery_events + " " + m.last_event.system_fault;
    if (m.last_event.system_fault != "0x0" && !m.last_event.system_fault.empty()) add_fault(r.faults, "other", Severity::kInfo, "event: " + m.last_event.system_fault);
  }
  long long severe = 0;
  for (const auto& c : m.counters)
    for (const pylontech::StatCounterInfo& info : pylontech::stat_catalog())
      if (info.severe && c.first == info.key) severe += c.second;
  if (severe > r.history_events) r.history_events = static_cast<int>(severe > 1000000 ? 1000000 : severe);
  r.faults_read = true;
}

// ---- Pylontech battery pack system (host): the four bytes of the answer to 0x62 --------------------------------------------------------------------------------
// The layout is the one of the public "Battery compatibility" guide that lists the command (section "Obtaining the alarm information status of the battery pack system"): system alarm
// status 1 and 2, then system protection status 1 and 2, one bit each, 1 = triggered. An alarm is a limit that is near, a protection is a circuit the battery has opened.
inline void pylontech_system_word(const std::uint8_t* d, std::vector<Fault>& out) {
  struct Pair { std::uint8_t byte, bit; const char* key; const char* raw; };
  static const Pair kAlarms[] = {
      {0, 7, "pack_over_voltage", "alarm: module total voltage high"}, {0, 6, "pack_under_voltage", "alarm: module total voltage low"}, {0, 5, "cell_over_voltage", "alarm: cell voltage high"},
      {0, 4, "cell_under_voltage", "alarm: cell voltage low"}, {0, 3, "charge_over_temp", "alarm: cell temperature high"}, {0, 2, "charge_under_temp", "alarm: cell temperature low"},
      {0, 1, "mos_over_temp", "alarm: MOSFET temperature high"}, {0, 0, "cell_diff_high", "alarm: cell voltage consistency"}, {1, 7, "other", "alarm: cell temperature consistency"},
      {1, 6, "charge_over_current", "alarm: charge over current"}, {1, 5, "discharge_over_current", "alarm: discharge over current"}, {1, 4, "comm_fault", "alarm: internal communication"}};
  static const Pair kProtections[] = {
      {2, 7, "pack_over_voltage", "protect: module total voltage over"}, {2, 6, "pack_under_voltage", "protect: module total voltage under"}, {2, 5, "cell_over_voltage", "protect: cell voltage over"},
      {2, 4, "cell_under_voltage", "protect: cell voltage under"}, {2, 3, "charge_over_temp", "protect: cell over temperature"}, {2, 2, "charge_under_temp", "protect: cell under temperature"},
      {2, 1, "mos_over_temp", "protect: MOSFET over temperature"}, {3, 6, "charge_over_current", "protect: charge over current"}, {3, 5, "discharge_over_current", "protect: discharge over current"},
      {3, 3, "other", "protect: system failure"}};
  for (const Pair& p : kAlarms) if ((d[p.byte] >> p.bit) & 1) add_fault(out, p.key, Severity::kAlarm, p.raw);
  for (const Pair& p : kProtections) if ((d[p.byte] >> p.bit) & 1) add_fault(out, p.key, Severity::kFault, p.raw);
}

// The reply to 0x62 in what was received: a frame of the battery (CID1 0x46) with a return code of 0 and an INFO of exactly four bytes. The last good one is taken.
inline bool scan_pylontech_system(const std::vector<std::uint8_t>& rx, BatteryReading& r) {
  bool found = false;
  std::string text(rx.begin(), rx.end());
  std::size_t at = 0;
  while ((at = text.find('~', at)) != std::string::npos) {
    const std::size_t end = text.find('\r', at);
    if (end == std::string::npos) break;
    pylontech::Frame frame;
    if (pylontech::parse_frame(std::string_view(text).substr(at, end - at + 1), frame) && frame.cid1 == 0x46 && frame.cid2 == 0 && frame.info.size() == 8) {
      std::uint8_t d[4];
      bool good = true;
      for (std::size_t i = 0; i < 4; ++i) {
        unsigned v = 0;
        for (std::size_t k = 0; k < 2; ++k) { const char c = frame.info[i * 2 + k]; v = v * 16 + static_cast<unsigned>(c >= 'A' ? c - 'A' + 10 : c - '0'); if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F'))) good = false; }
        d[i] = static_cast<std::uint8_t>(v);
      }
      if (good) { std::vector<Fault> list; pylontech_system_word(d, list); r.faults = list; found = true; }
    }
    at = end + 1;
  }
  r.faults_read = r.faults_read || found;
  return found;
}

// ---- Pylontech RS485: the answer to 0x44 (alarm information of a module) ------------------------------------------------------------------------------
// The layout of section "get alarm info" of the maker's "RS485 protocol, low voltage" V3.3: a data flag, the command value, the number of cells M and a byte for each (00 normal,
// 01 below the lower limit, 02 above the higher one, F0 other), the number of temperatures N and a byte for each, a byte for the charge current, the module voltage and the discharge
// current, and five status bytes (1: protections; 2: which switches are on; 4 and 5: cells judged abnormal). False, and nothing changed, when the text does not fill that layout exactly.
inline bool pylontech_alarm_info(std::string_view info, BatteryReading& r) {
  pylontech::detail::HexReader in(info);
  in.take(2);
  in.take(2);
  const long cells = in.take(2);
  if (!in.ok() || cells < 8 || cells > 16) return false;
  std::vector<long> cell(static_cast<std::size_t>(cells));
  for (long& c : cell) c = in.take(2);
  const long temperatures = in.take(2);
  if (!in.ok() || temperatures < 1 || temperatures > 8) return false;
  std::vector<long> temperature(static_cast<std::size_t>(temperatures));
  for (long& t : temperature) t = in.take(2);
  const long charge = in.take(2), voltage = in.take(2), discharge = in.take(2);
  long status[5];
  for (long& s : status) s = in.take(2);
  if (!in.done()) return false;
  std::vector<Fault> list;
  for (std::size_t i = 0; i < cell.size(); ++i)
    if (cell[i] != 0) add_fault(list, cell[i] == 1 ? "cell_under_voltage" : cell[i] == 2 ? "cell_over_voltage" : "other", Severity::kFault, "cell " + std::to_string(i + 1));
  for (std::size_t i = 0; i < temperature.size(); ++i)
    if (temperature[i] != 0) add_fault(list, temperature[i] == 1 ? "charge_under_temp" : temperature[i] == 2 ? "charge_over_temp" : "sensor_fault", Severity::kFault, "temperature " + std::to_string(i + 1));
  if (charge != 0) add_fault(list, "charge_over_current", Severity::kFault, "charge current");
  if (voltage != 0) add_fault(list, voltage == 1 ? "pack_under_voltage" : voltage == 2 ? "pack_over_voltage" : "other", Severity::kFault, "module voltage");
  if (discharge != 0) add_fault(list, "discharge_over_current", Severity::kFault, "discharge current");
  struct Bit1 { int bit; const char* key; const char* raw; };
  static const Bit1 kStatus1[] = {{7, "pack_under_voltage", "module UV"}, {6, "charge_over_temp", "charge over temperature"}, {5, "discharge_over_temp", "discharge over temperature"},
                                  {4, "discharge_over_current", "DOC"}, {2, "charge_over_current", "COC"}, {1, "cell_under_voltage", "cell UV"}, {0, "pack_over_voltage", "module OV"}};
  for (const Bit1& b : kStatus1) if ((status[0] >> b.bit) & 1) add_fault(list, b.key, Severity::kFault, b.raw);
  for (int i = 0; i < 16; ++i)
    if ((status[3 + i / 8] >> (i % 8)) & 1) add_fault(list, "other", Severity::kFault, "cell " + std::to_string(i + 1) + " judged abnormal");
  r.discharge_mos = static_cast<int>((status[1] >> 2) & 1);
  r.charge_mos = static_cast<int>((status[1] >> 1) & 1);
  r.faults = list;
  r.faults_read = true;
  return true;
}

// The last frame heard from the battery, when it is the answer to 0x44.
inline bool scan_pylontech_alarm(const std::vector<std::uint8_t>& rx, BatteryReading& r) {
  const std::string text(rx.begin(), rx.end());
  const std::size_t start = text.rfind('~');
  if (start == std::string::npos) return false;
  pylontech::Frame frame;
  if (!pylontech::parse_frame(std::string_view(text).substr(start), frame) || frame.cid1 != 0x46 || frame.cid2 != 0) return false;
  return pylontech_alarm_info(frame.info, r);
}

// ---- the words of an inverter ------------------------------------------------------------------------------------------------------------------

inline void inverter_word(const std::string& name, std::vector<Fault>& out) {
  struct Map { const char* name; const char* key; Severity severity; };
  static const Map kMap[] = {
      {"pv_loss", "pv_loss", Severity::kWarning}, {"inverter_fault", "inverter_fault", Severity::kFault}, {"bus_over", "bus_voltage", Severity::kFault}, {"bus_under", "bus_voltage", Severity::kFault},
      {"bus_soft_fail", "bus_voltage", Severity::kFault}, {"line_fail", "grid_loss", Severity::kAlarm}, {"opv_short", "other", Severity::kFault}, {"inverter_voltage_low", "inverter_fault", Severity::kFault},
      {"inverter_voltage_high", "inverter_fault", Severity::kFault}, {"over_temperature", "over_temperature", Severity::kFault}, {"fan_locked", "fan_locked", Severity::kFault},
      {"battery_voltage_high", "battery_voltage_high", Severity::kFault}, {"battery_low", "battery_low", Severity::kWarning}, {"battery_under_shutdown", "battery_low", Severity::kFault},
      {"battery_derating", "other", Severity::kWarning}, {"overload", "overload", Severity::kAlarm}, {"eeprom_fault", "eeprom_fault", Severity::kFault},
      {"inverter_over_current", "inverter_fault", Severity::kFault}, {"inverter_soft_fail", "inverter_fault", Severity::kFault}, {"self_test_fail", "inverter_fault", Severity::kFault},
      {"op_dc_voltage_over", "inverter_fault", Severity::kFault}, {"battery_open", "battery_open", Severity::kFault}, {"current_sensor_fail", "current_sensor", Severity::kFault},
      {"battery_short", "short_circuit", Severity::kFault}, {"power_limit", "other", Severity::kWarning}, {"pv_voltage_high", "pv_voltage_high", Severity::kAlarm},
      {"mppt_overload_fault", "overload", Severity::kFault}, {"mppt_overload_warning", "overload", Severity::kWarning}, {"battery_too_low_to_charge", "battery_low", Severity::kWarning},
      {"battery_weak", "battery_low", Severity::kWarning}, {"battery_equalisation", "other", Severity::kInfo}, {"mains_waveform", "grid_voltage_range", Severity::kWarning},
      {"mains_low_voltage", "grid_voltage_range", Severity::kWarning}, {"mains_over_frequency", "grid_frequency_range", Severity::kWarning}, {"mains_low_frequency", "grid_frequency_range", Severity::kWarning},
      {"pv_low_voltage", "pv_loss", Severity::kWarning}, {"pv_energy_low", "pv_loss", Severity::kInfo}, {"battery_open", "battery_open", Severity::kFault},
      {"parallel_communication", "parallel_fault", Severity::kFault}, {"parallel_output_mode", "parallel_fault", Severity::kWarning}, {"parallel_battery_difference", "parallel_fault", Severity::kWarning},
      {"battery_not_recovered", "battery_low", Severity::kWarning}, {"grid_voltage_high", "grid_voltage_range", Severity::kAlarm}, {"grid_voltage_low", "grid_voltage_range", Severity::kAlarm},
      {"grid_frequency_high", "grid_frequency_range", Severity::kAlarm}, {"grid_frequency_low", "grid_frequency_range", Severity::kAlarm}, {"grid_fault", "grid_loss", Severity::kAlarm},
      {"battery_under", "battery_low", Severity::kFault}, {"battery_discharge_low", "battery_low", Severity::kWarning}, {"emergency_power_off", "inverter_fault", Severity::kFault},
      {"ground_loss", "inverter_fault", Severity::kFault}, {"pv1_loss", "pv_loss", Severity::kWarning}, {"pv2_loss", "pv_loss", Severity::kWarning}, {"pv_fail", "pv_loss", Severity::kAlarm},
      {"initial_fail", "inverter_fault", Severity::kFault}, {"external_flash_fail", "eeprom_fault", Severity::kFault}};
  for (const Map& m : kMap) if (name == m.name) { add_fault(out, m.key, m.severity, name); return; }
  // a code the maker's document names only by number: shown as it is, never hidden
  add_fault(out, "other", Severity::kAlarm, name);
}

}  // namespace armor::solarhmi::tester::faults
