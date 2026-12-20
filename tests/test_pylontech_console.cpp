// ARMOR-NODE-SOLAR-HMI host tests - the texts of a Pylontech console that the stack reader takes apart: the table of cells with its temperature, charge and balancing columns, the
// counters of `stat`, the entry of the event log, the table of `pwr` with the transistor column, the figures that are left out for being impossible, and the hexadecimal reader.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <string>
#include <vector>

#include "../core/pylontech.hpp"
#include "check.hpp"

using namespace armor::solar::pylontech;

static bool near(double a, double b) { return a - b < 0.0005 && b - a < 0.0005; }

static void cell_table() {
  const std::string table =
      "Battery  Volt     Curr     Tempr    Base State   Volt. State  Curr. State  Temp. State  Coulomb\n"
      "0        3330     -3       12000    Normal       Normal       Normal       Normal       94%   47019 mAH  N\n"
      "1        3331     -3       12500    Normal       Normal       Normal       High         93%   46000 mAH  Y\n"
      "2        3329     -3       12500    Normal       Normal       Normal       Normal       95%   48000 mAH  Y\n";
  std::vector<double> cells;
  double remaining = 0;
  int balancing = 0;
  std::vector<int> which;
  BatExtras extras;
  CHECK(parse_bat(table, cells, &remaining, &balancing, &which, &extras) == 3);
  CHECK(cells.size() == 3 && near(cells[1], 3.331) && near(remaining, 46.0) && balancing == 2 && which.size() == 2 && which[0] == 1 && which[1] == 2);
  CHECK(extras.temperatures_c.size() == 3 && near(extras.temperatures_c[1], 12.5) && extras.temperature_states[1] == "High");
  CHECK(extras.coulomb.size() == 3 && extras.coulomb[2] == 95 && extras.mah.size() == 3 && extras.mah[0] == 47019);

  // a table printed with " - " between its columns reads the same
  std::string dashes = table;
  for (std::size_t at = dashes.find("  "); at != std::string::npos; at = dashes.find("  ", at + 3)) dashes.replace(at, 2, " - ");
  CHECK(parse_bat(dashes, cells, &remaining, &balancing) == 3 && cells.size() == 3);

  // a row without the Y/N column: the battery does not say how many are balanced, which is not "none"
  const std::string no_balance = "0 3330 -3 12000 Normal Normal Normal Normal 94% 47019 mAH\n1 3331 -3 12000 Normal Normal Normal Normal 94% 47019 mAH\n";
  CHECK(parse_bat(no_balance, cells, &remaining, &balancing, &which, &extras) == 2);
  CHECK(balancing == -1 && which.empty() && near(remaining, 47.019) && extras.mah.size() == 2);

  // a row that lacks the temperature, the charge or the milliampere-hours spoils only that column
  const std::string short_rows = "0 3330 -3 12000 Normal Normal Normal Normal 94% 47019 mAH N\n1 3331 -3\n2 3332 -3 99000000 Normal\n";
  CHECK(parse_bat(short_rows, cells, nullptr, nullptr, nullptr, &extras) == 3);
  CHECK(extras.temperatures_c.empty() && extras.coulomb.empty() && extras.mah.empty());
  const std::string no_charge = "0 3330 -3 12000 Normal Normal Normal Normal 94 47019 mAH N\n";
  CHECK(parse_bat(no_charge, cells, nullptr, nullptr, nullptr, &extras) == 1 && extras.coulomb.empty() && extras.temperatures_c.size() == 1 && extras.mah.size() == 1);

  // cells out of order, or a voltage that cannot be: the table is not trusted at all
  CHECK(parse_bat("0 3330 -3\n2 3331 -3\n", cells, nullptr, nullptr, nullptr, &extras) == 0 && cells.empty() && extras.temperatures_c.empty() && extras.coulomb.empty());
  CHECK(parse_bat("0 3330 -3\n1 99999 -3\n", cells, nullptr, nullptr, nullptr, &extras) == 0);
  CHECK(parse_bat("no table here\n\n", cells) == 0);
  CHECK(parse_bat("0 3330 -3 12000 Normal Normal Normal Normal 94% 47019 mAH N", cells) == 1);   // the last line has no line break
}

static void counters_of_stat() {
  Module m;
  const std::string stat =
      "Device name       : US3000C\n"
      "Charge Times      : 123\n"
      "Bat OV Times      : abc\n"
      "BAT UV Times      : 7\n"
      "Data Items        : 12345678901\n"
      "Reset Times       :\n"
      "Charge Times      : 124\n";
  const int found = parse_info(stat, m);
  CHECK(found == 4);   // the model and three counters (one of them told twice)
  CHECK(m.model == "US3000C" && m.counters.size() == 2);
  CHECK(m.counters[0].first == "charge_times" && m.counters[0].second == 124 && m.counters[1].first == "bat_uv_times" && m.counters[1].second == 7);
  // the rated capacity of the specification is the full one when no line says it; the learned capacity gives the health
  Module sized;
  CHECK(parse_info("Specification : 48V/74AH\nPwr Coulomb : 266400000\nRemain Capacity : 37000 mAH\n", sized) == 3);
  CHECK(near(sized.full_capacity_ah, 74.0) && sized.health_percent == 100 && near(sized.capacity_ah, 37.0));
  Module learned;
  CHECK(parse_info("Total Capacity : 50 Ah\nPwr Coulomb : 90000000\n", learned) == 2);
  CHECK(learned.health_percent == 50 && near(learned.full_capacity_ah, 50.0));
}

static void entry_of_the_event_log() {
  const std::string entry =
      "@\n"
      "Voltage : 1\n"
      "Item Index        : 5\n"
      "Time              : 17-05-13 20:52:58\n"
      "Voltage           : 48500 mV\n"
      "Current           : -1000 mA\n"
      "Temperature       : 25000 mC\n"
      "Percent           : 85 %\n"
      "Base State        : Charge\n"
      "Volt. State       : Normal\n"
      "Curr. State       : Normal\n"
      "Tempr. State      : Normal\n"
      "Coul. Status      : Full\n"
      "Power Events      : 0x2        PHV\n"
      "Bat Events        : 0x0\n"
      "System Fault      : 0x0\n"
      "no colon on this line\n"
      "----------------------\n"
      "Voltage           : 1 mV\n";
  Event e;
  CHECK(parse_event(entry, e));
  CHECK(e.valid && e.index == 5 && e.time == "17-05-13 20:52:58" && near(e.voltage_v, 48.5) && near(e.current_a, -1.0) && near(e.temperature_c, 25.0) && e.percent == 85);
  CHECK(e.base_state == "Charge" && e.voltage_state == "Normal" && e.current_state == "Normal" && e.temperature_state == "Normal" && e.coulomb_state == "Full");
  CHECK(e.power_events == "0x2 PHV" && e.battery_events == "0x0" && e.system_fault == "0x0");
  // figures that are not figures, a percentage beyond 100, a word that is too long: not taken
  Event odd;
  CHECK(parse_event("Item Index : 1\nTime : 17-05-13 20:52:58\nVoltage : none\nCurrent : x\nTemperature : y\nPercent : 101\nBase State : " + std::string(60, 'A') + "\nSystem Fault : 0x40 VOLT err", odd));
  CHECK(odd.percent == -1 && odd.base_state.empty() && near(odd.voltage_v, 0) && odd.system_fault == "0x40 VOLT err");
  // no index, no time, an index that is not a number
  Event none;
  CHECK(!parse_event("Time : 17-05-13 20:52:58\nVoltage : 3 mV\n", none) && !none.valid);
  CHECK(!parse_event("Item Index : 4\nVoltage : 3 mV\n", none));
  CHECK(!parse_event("Item Index : -3\nTime : 17-05-13 20:52:58\n", none));
  CHECK(!parse_event("", none));
}

static void table_of_pwr_with_transistors() {
  const std::string text =
      "Power Volt Curr Tempr Tlow Thigh Vlow Vhigh Base.St Volt.St Curr.St Temp.St Coulomb Time B.V.St B.T.St M.T.St MosTempr\n"
      "1 50000 1000 25000 24000 26000 3300 3350 Charge Normal Normal Normal 80% 2020-01-01 12:00:00 Normal Normal Normal 30000\n"
      "3 Absent\n"
      "2 49000 -500 24000 23000 25000 3290 3340 Dischg Normal Normal High 60% 2020-01-01 12:00:01 Low High Normal 31000\n"
      "2 49000 -500 24000 23000 25000 3290 3340 Dischg Normal Normal High 60% 2020-01-01 12:00:01 Low High Normal 31000\n"
      "7 not enough\n"
      "0 1 2 3\n";
  std::vector<Module> modules;
  CHECK(parse_pwr(text, modules) == 3);
  CHECK(modules[0].number == 1 && modules[0].has_mos_temperature && near(modules[0].mos_temperature_c, 30.0) && modules[0].temperatures_c.size() == 2 && modules[0].console_temperatures);
  CHECK(modules[0].battery_time.view() == "2020-01-01 12:00:00" && modules[0].soc_percent == 80 && modules[0].cell_voltage_state == "Normal");
  CHECK(!modules[1].present && modules[1].base_state == "Absent");
  CHECK(modules[2].temperature_state == "High" && modules[2].cell_voltage_state == "Low" && modules[2].cell_temperature_state == "High" && modules[2].soc_percent == 60);
}

static void figures_that_are_impossible() {
  Module m;
  m.capacity_ah = 200000;       // both capacities are beyond any battery: they are named once
  m.full_capacity_ah = 300000;
  m.voltage_v = 5000;
  m.current_a = 5000;
  m.cell_low_v = 20;
  m.soc_percent = 200;
  keep_plausible(m);
  int capacity = 0;
  for (const char* left : m.left_out) if (std::string(left) == "capacity") ++capacity;
  CHECK(capacity == 1 && m.capacity_ah == -1 && m.full_capacity_ah == -1 && !m.has_voltage && !m.has_current && m.soc_percent == -1);
  keep_plausible(m);   // a second look finds nothing new to name
  int again = 0;
  for (const char* left : m.left_out) if (std::string(left) == "capacity") ++again;
  CHECK(again == 1);
}

static void hexadecimal_reader() {
  std::vector<AnalogModule> out;
  CHECK(!read_analog("0001ZZ", true, out) && out.empty());
  CHECK(!read_analog("00", true, out));
  CHECK(!read_analog("000F", true, out));   // the count of modules is beyond what a stack has... but the text is too short
  detail::HexReader reader("12G4");
  CHECK(reader.take(2) == 0x12 && reader.ok());
  CHECK(reader.take(2) == 0 && !reader.ok() && reader.take(1) == 0);
  CHECK(!reader.done());
}

int main() {
  cell_table();
  counters_of_stat();
  entry_of_the_event_log();
  table_of_pwr_with_transistors();
  figures_that_are_impossible();
  hexadecimal_reader();
  FINISH("test_pylontech_console");
}
