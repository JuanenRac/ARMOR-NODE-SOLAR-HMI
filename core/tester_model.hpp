// ARMOR-NODE-SOLAR-HMI - the battery and inverter checker: the common model of what a reading says, the catalogue of protocols and ports, and the catalogue of faults with their meaning.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Every protocol, whatever its port, ends in one BatteryReading or one InverterReading, so that the evaluation (tester_eval.hpp), the report (tester_report.hpp) and the screen know
// nothing of any maker. READ ONLY: nothing in the checker builds a request that writes (tester_gate.hpp holds the closed lists).
// NOT VERIFIED ON A BOARD OR ON ANY BATTERY OR INVERTER: the layouts are those of the makers' public documents, tested against frames made up from them.
#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#include "driver_bms.hpp"
#include "equipment_driver.hpp"
#include "pylontech.hpp"
#include "voltronic.hpp"

namespace armor::solarhmi::tester {

// the readers of the solar node (core/pylontech.hpp, core/driver_*.hpp, core/voltronic*.hpp) are copied here as they are
namespace pylontech = ::armor::solar::pylontech;
namespace drivers = ::armor::solar::drivers;
namespace voltronic = ::armor::solar::voltronic;
namespace battery = ::armor::solar::battery;

constexpr double kUnknown = std::numeric_limits<double>::quiet_NaN();
inline bool known(double v) { return !std::isnan(v); }

// ---- ports and protocols ---------------------------------------------------------------------------------------------------------------

enum class Port : std::uint8_t { kRs485, kRs232, kTtl, kCan };   // RS485 (on the board), RS232 (MAX3232 of the adaptation board), TTL UART, CAN (transceiver of the adaptation board)

enum class Kind : std::uint8_t { kBattery, kInverter };

struct ProtocolInfo {
  const char* key;        // stable id: the settings, the report and the text of the screen use it
  const char* name;       // as people call it
  Kind kind;
  Port port;
  int baud;               // 8N1; CAN: the bit rate in kbit/s
  bool needs_adapter;     // a level converter, a transceiver or a connector that the board does not have (see the design)
  bool verified;          // true only after a real unit has been read: nothing is yet
};

constexpr std::size_t kProtocolCount = 26;
constexpr ProtocolInfo kProtocols[kProtocolCount] = {
    {"pylontech-console", "Pylontech console", Kind::kBattery, Port::kRs232, 115200, true, false},
    {"pylontech-rs485", "Pylontech RS485", Kind::kBattery, Port::kRs485, 115200, false, false},
    {"pylontech-system", "Pylontech system (host, 0x61 and 0x62)", Kind::kBattery, Port::kRs485, 9600, false, false},
    {"pylontech-can", "Pylontech CAN", Kind::kBattery, Port::kCan, 500, true, false},
    {"daly", "Daly BMS", Kind::kBattery, Port::kTtl, 9600, false, false},
    {"daly-rs485", "Daly BMS (RS485)", Kind::kBattery, Port::kRs485, 9600, false, false},
    {"jbd", "JBD (Xiaoxiang) BMS", Kind::kBattery, Port::kTtl, 9600, false, false},
    {"jk", "JK BMS", Kind::kBattery, Port::kRs485, 115200, false, false},
    {"voltronic-pi30", "Voltronic / Axpert / Easun (PI30)", Kind::kInverter, Port::kRs232, 2400, true, false},
    {"voltronic-pi18", "Voltronic / MPP Solar (PI18)", Kind::kInverter, Port::kRs232, 2400, true, false},
    {"modbus-smg2", "Easun / ISolar SMG II (Modbus)", Kind::kInverter, Port::kRs485, 9600, false, false},
    {"modbus-srne", "SRNE hybrid (Modbus)", Kind::kInverter, Port::kRs485, 9600, false, false},
    {"ant", "ANT-BMS", Kind::kBattery, Port::kTtl, 19200, false, false},
    {"voltronic-pi41", "Voltronic PI41", Kind::kInverter, Port::kRs232, 2400, true, false},
    {"voltronic-pi34", "Voltronic PI34 (MPPT)", Kind::kInverter, Port::kRs232, 2400, true, false},
    {"voltronic-pi00", "Voltronic PI00 (no CRC)", Kind::kInverter, Port::kRs232, 2400, true, false},
    {"voltronic-revo", "Voltronic REVO", Kind::kInverter, Port::kRs232, 2400, true, false},
    {"modbus-srne-mppt", "SRNE MPPT (Modbus)", Kind::kInverter, Port::kRs485, 9600, false, false},
    {"vedirect-mppt", "Victron VE.Direct charger", Kind::kInverter, Port::kTtl, 19200, false, false},
    {"modbus-table", "Modbus register table (Deye, Sunsynk, Solis, Growatt, GoodWe)", Kind::kInverter, Port::kRs485, 9600, false, false},
    {"vedirect-monitor", "Victron VE.Direct battery monitor", Kind::kBattery, Port::kTtl, 19200, false, false},
    {"vedirect-inverter", "Victron VE.Direct inverter", Kind::kInverter, Port::kTtl, 19200, false, false},
    {"voltronic-pi30max", "Voltronic PI30 MAX (two PV inputs)", Kind::kInverter, Port::kRs232, 2400, true, false},
    {"voltronic-pi17", "Voltronic / InfiniSolar (PI17)", Kind::kInverter, Port::kRs232, 2400, true, false},
    {"modbus-growatt", "Growatt (Modbus RTU Protocol II)", Kind::kInverter, Port::kRs485, 9600, false, false},
    {"dyness", "Dyness B4850 / B3 (RS485, 0x42 and 0x47)", Kind::kBattery, Port::kRs485, 9600, false, false},
};

// The address a reader asks when the person has not chosen one: 2 for a Pylontech or Dyness master (as the node), 1 for a Modbus unit; 0 for the readers that have none.
inline std::uint8_t usual_address(std::string_view key) {
  if (key == "pylontech-rs485" || key == "dyness") return 2;
  if (key.rfind("modbus-", 0) == 0) return 1;
  return 0;
}
// Whether the person may choose the address of a reader.
inline bool has_address(std::string_view key) { return usual_address(key) != 0; }

inline const ProtocolInfo* protocol(std::string_view key) {
  for (const ProtocolInfo& p : kProtocols) if (key == p.key) return &p;
  return nullptr;
}

inline const char* port_key(Port port) {
  switch (port) { case Port::kRs485: return "rs485"; case Port::kRs232: return "rs232"; case Port::kTtl: return "ttl"; case Port::kCan: return "can"; }
  return "";
}

// ---- faults ------------------------------------------------------------------------------------------------------------------------------

enum class Severity : std::uint8_t { kInfo, kWarning, kAlarm, kFault };   // a protection that opened the circuit or a fault is kFault; a limit about to be reached is kWarning

// The keys of the faults the checker names (the screen has a text for each one: "ft_<key>"). The word a unit uses is kept in `raw`.
constexpr const char* kFaultKeys[] = {
    "cell_over_voltage", "cell_under_voltage", "pack_over_voltage", "pack_under_voltage", "charge_over_current", "discharge_over_current", "short_circuit", "charge_over_temp",
    "charge_under_temp", "discharge_over_temp", "discharge_under_temp", "mos_over_temp", "mos_fault", "sensor_fault", "afe_fault", "comm_fault", "cell_diff_high", "soc_low", "eeprom_fault",
    "balance_fault", "grid_loss", "grid_voltage_range", "grid_frequency_range", "pv_loss", "pv_voltage_high", "bus_voltage", "inverter_fault", "over_temperature", "fan_locked", "overload",
    "battery_low", "battery_open", "battery_voltage_high", "current_sensor", "parallel_fault", "other"};
constexpr std::size_t kFaultKeyCount = sizeof(kFaultKeys) / sizeof(kFaultKeys[0]);

inline bool fault_key_known(std::string_view key) {
  for (const char* k : kFaultKeys) if (key == k) return true;
  return false;
}

struct Fault {
  std::string key;       // one of kFaultKeys
  Severity severity = Severity::kWarning;
  std::string raw;       // the unit's own word or code ("PHV", "fault_bit_4", "0x40 VOLT err")
};

inline void add_fault(std::vector<Fault>& list, const char* key, Severity severity, const std::string& raw = "") {
  if (list.size() >= 48) return;
  for (const Fault& f : list) if (f.key == key && f.raw == raw) return;
  list.push_back({key, severity, raw});
}

// ---- the readings -------------------------------------------------------------------------------------------------------------------------

// The state of a switch the unit reports: -1 it does not say, 0 open, 1 closed.
struct BatteryReading {
  bool valid = false;
  std::string protocol;                 // the key of kProtocols
  std::string model, serial, firmware;
  int modules = 1;
  double pack_v = kUnknown;
  double current_a = kUnknown;          // positive: charging
  int soc_percent = -1;
  int soh_percent = -1;                 // the health the battery says of itself; -1 when it does not
  double remaining_ah = -1, full_ah = -1, rated_ah = -1;   // remaining; the full capacity the battery has learned; the nominal one
  int cycles = -1;
  int cells_expected = -1;
  std::vector<double> cells_v;
  std::vector<double> temps_c;          // cells and sensors
  double mos_temp_c = kUnknown;
  int charge_mos = -1, discharge_mos = -1;
  int balancing = -1;
  std::vector<Fault> faults;            // from the unit's own fault, alarm and protection words, or its event log
  bool faults_read = false;             // the unit has a fault list and it was read (an empty list then means "no faults")
  int history_events = -1;              // the times the unit counted a protection or an error in its life (the severe counters of a Pylontech `stat`); -1 when it does not count
  double resistance_mohm = kUnknown;    // the resistance of the whole pack worked out from two readings at different currents (tester_eval.hpp), when the session had them
  std::string fault_log;                // the newest line of the unit's event log, as printed ("" when it has none)

  double cell_min() const { double m = kUnknown; for (double v : cells_v) if (v > 0.1 && (!known(m) || v < m)) m = v; return m; }
  double cell_max() const { double m = kUnknown; for (double v : cells_v) if (v > 0.1 && (!known(m) || v > m)) m = v; return m; }
  double temp_min() const { double m = kUnknown; for (double t : temps_c) if (!known(m) || t < m) m = t; return m; }
  double temp_max() const { double m = kUnknown; for (double t : temps_c) if (!known(m) || t > m) m = t; return m; }
};

struct InverterReading {
  bool valid = false;
  std::string protocol;
  std::string model, serial, firmware;
  std::string mode;                     // power_on, standby, line, battery, fault, bypass ... ("" when unknown)
  double grid_v = kUnknown, grid_hz = kUnknown, out_v = kUnknown, out_hz = kUnknown;
  double out_w = kUnknown, out_va = kUnknown, load_percent = kUnknown;
  double pv_v = kUnknown, pv_w = kUnknown, bus_v = kUnknown;
  double battery_v = kUnknown, battery_a = kUnknown;    // battery_a: positive charging
  int battery_percent = -1;
  double temp_c = kUnknown;
  std::vector<Fault> faults;            // the active faults and warnings
  bool faults_read = false;
};

// ---- from what the drivers of the solar node read --------------------------------------------------------------------------------------

inline BatteryReading battery_from(const pylontech::Module& m, const char* proto) {
  BatteryReading r;
  r.valid = m.present || !m.cells_v.empty() || m.voltage_v > 0;
  r.protocol = proto;
  r.model = m.model;
  r.serial = m.plate.serial;
  r.firmware = !m.main_soft_version.empty() ? m.main_soft_version : m.soft_version;
  r.pack_v = m.has_voltage && m.voltage_v > 0 ? m.voltage_v : kUnknown;
  r.current_a = m.has_current ? m.current_a : kUnknown;
  r.soc_percent = m.soc_percent;
  r.soh_percent = m.health_percent;
  r.remaining_ah = m.capacity_ah;
  r.full_ah = m.full_capacity_ah;
  r.cycles = m.cycles;
  r.cells_expected = m.cell_count;
  r.cells_v = m.cells_v;
  r.temps_c = m.temperatures_c;
  if (r.temps_c.empty() && m.has_temperature && (m.temperature_c != 0 || m.temperature_high_c != 0)) r.temps_c.push_back(m.temperature_c);
  r.charge_mos = m.charge_mos;
  r.discharge_mos = m.discharge_mos;
  r.balancing = m.balancing;
  return r;
}

}  // namespace armor::solarhmi::tester
