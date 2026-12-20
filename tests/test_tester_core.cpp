// ARMOR-NODE-SOLAR-HMI host tests - the checker of batteries and inverters: the gate of what it may send, the thresholds file, the evaluation, the fault words, CAN and the report.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <string>
#include <vector>

#include "check.hpp"
#include "tester_can.hpp"
#include "tester_eval.hpp"
#include "tester_faults.hpp"
#include "tester_gate.hpp"
#include "tester_report.hpp"
#include "screen_text.hpp"
#include "tester_catalog.hpp"
#include "tester_choice.hpp"
#include "tester_sim.hpp"

using namespace armor::solarhmi::tester;
namespace json = armor::json;
using armor::solarhmi::tester::sim::Bytes;

namespace {
Bytes text(const std::string& s) { return Bytes(s.begin(), s.end()); }
bool ok(const char* proto, const Bytes& b) { return gate::allowed(proto, b.data(), b.size()); }
bool has_fault(const BatteryReading& r, const char* key) { for (const Fault& f : r.faults) if (f.key == key) return true; return false; }
bool has_reason(const Evaluation& e, const char* key) { for (const Reason& r : e.reasons) if (r.key == key) return true; return false; }

BatteryReading from_pack(const sim::Pack& p) {
  BatteryReading r;
  r.valid = true;
  r.protocol = "daly";
  for (int mv : p.cells_mv) r.cells_v.push_back(mv / 1000.0);
  r.temps_c = p.temps_c;
  r.pack_v = p.voltage_v();
  r.current_a = p.current_a;
  r.soc_percent = p.soc;
  r.cycles = p.cycles;
  r.full_ah = p.full_ah;
  r.rated_ah = 100;
  r.faults_read = true;
  return r;
}
}  // namespace

int main() {
  // ---- the gate: the closed lists ----
  for (const char* line : {"\rpwr\r", "pwr\r", "pwr 2\r", "pwrsys\r", "bat 1\r", "info 16\r", "stat 3\r", "soh 4\r", "data event 628\r"}) CHECK(ok("pylontech-console", text(line)));
  for (const char* line : {"login debug\r", "login\r", "\rlogin debug\r", "pwr\n", "pwr", "config\r", "ctrl\r", "shut\r", "reset\r", "debug\r", "bat 0\r", "bat 17\r", "bat 1;reset\r",
                           "data event\r", "data event x\r", "data clear\r", "pwr 1 2\r", "bat\r", "hello\r", "\r\r"}) CHECK(!ok("pylontech-console", text(line)));
  CHECK(gate::allowed("pylontech-console", nullptr, 0));   // nothing to send is nothing wrong
  {
    std::string why;
    const Bytes login = text("login debug\r");
    CHECK(!gate::allowed("pylontech-console", login.data(), login.size(), &why) && why == "not_a_reading_command");
    CHECK(!gate::allowed("no-such-protocol", login.data(), login.size(), &why) && why == "unknown_protocol");
    const Bytes big(65, 'a');
    CHECK(!gate::allowed("pylontech-console", big.data(), big.size(), &why) && why == "too_long");
  }
  for (std::uint8_t id = 0x90; id <= 0x98; ++id) CHECK(ok("daly", drivers::DalyDriver::request(id)));
  {
    Bytes write = drivers::DalyDriver::request(0x90);
    write[2] = 0xD9;   // a command that writes
    unsigned sum = 0;
    for (int i = 0; i < 12; ++i) sum += write[static_cast<std::size_t>(i)];
    write[12] = static_cast<std::uint8_t>(sum);
    CHECK(!ok("daly", write));
    Bytes bad_sum = drivers::DalyDriver::request(0x90);
    bad_sum[12] ^= 1;
    CHECK(!ok("daly", bad_sum));
    Bytes with_data = drivers::DalyDriver::request(0x90);
    with_data[5] = 1;
    CHECK(!ok("daly", with_data));
    CHECK(ok("daly-rs485", drivers::DalyDriver::request(0x98)));
  }
  for (std::uint8_t c : {0x03, 0x04, 0x05}) CHECK(ok("jbd", drivers::JbdDriver::request(c)));
  {
    Bytes write{0xDD, 0x5A, 0x03, 0x00, 0xFF, 0xFD, 0x77};   // the writing frame of the same family
    CHECK(!ok("jbd", write));
    CHECK(!ok("jbd", drivers::JbdDriver::request(0x06)));
    CHECK(ok("jk", drivers::JkDriver::request()));
    Bytes jk_write = drivers::JkDriver::request();
    jk_write[8] = 0x02;   // command word "write"
    CHECK(!ok("jk", jk_write));
  }
  CHECK(ok("modbus-smg2", drivers::modbus_read(1, 0x100, 4)));
  CHECK(ok("modbus-table", sim::Bytes(drivers::modbus_read(1, 0x100, 64))));
  CHECK(!ok("modbus-table", drivers::modbus_read(1, 0x100, 65)));
  CHECK(!ok("modbus-table", drivers::modbus_read(1, 0x100, 0)));
  for (std::uint8_t function : {0x05, 0x06, 0x0F, 0x10, 0x2B, 0x17}) {
    Bytes b{1, function, 0x01, 0x00, 0x00, 0x01};
    const std::uint16_t crc = drivers::crc16_modbus(b.data(), b.size());
    b.push_back(static_cast<std::uint8_t>(crc));
    b.push_back(static_cast<std::uint8_t>(crc >> 8));
    CHECK(!ok("modbus-smg2", b));
  }
  {
    Bytes four{1, 0x04, 0x00, 0x10, 0x00, 0x02};
    const std::uint16_t crc = drivers::crc16_modbus(four.data(), four.size());
    four.push_back(static_cast<std::uint8_t>(crc)); four.push_back(static_cast<std::uint8_t>(crc >> 8));
    CHECK(ok("modbus-srne", four));
    four[7] ^= 0xFF;
    CHECK(!ok("modbus-srne", four));
  }
  for (const char* q : {"QPIGS", "QMOD", "QPIWS", "QPIRI", "QID", "QVFW"}) { Bytes b; CHECK(voltronic::build_command(q, b)); CHECK(ok("voltronic-pi30", b)); }
  {
    Bytes b;
    voltronic::build_command("QFLAG", b);
    CHECK(!ok("voltronic-pi30", b));   // a query that is not on the list
    Bytes setting{'P', 'O', 'P', '0', '2'};   // output priority: a setting
    const std::array<std::uint8_t, 2> crc = voltronic::wire_crc(setting.data(), setting.size());
    setting.push_back(crc[0]); setting.push_back(crc[1]); setting.push_back('\r');
    CHECK(!ok("voltronic-pi30", setting));
    for (const char* c : {"GS", "MOD", "FWS", "PIRI", "ID", "VFW"}) { Bytes g; CHECK(voltronic::pi18::build_command(c, g)); CHECK(ok("voltronic-pi18", g)); }
    Bytes set18 = text("^S006PEA");
    const std::array<std::uint8_t, 2> crc18 = voltronic::wire_crc(set18.data(), set18.size());
    set18.push_back(crc18[0]); set18.push_back(crc18[1]); set18.push_back('\r');
    CHECK(!ok("voltronic-pi18", set18));
  }
  {
    const Bytes any{0x01};
    CHECK(!ok("pylontech-can", any));
    CHECK(!ok("vedirect-monitor", any));
    CHECK(!ok("vedirect-inverter", any));
    const std::string frame = pylontech::build_frame(0x20, 2, 0x46, 0x42, "FF");
    CHECK(ok("pylontech-rs485", text(frame)));
    CHECK(!ok("pylontech-rs485", text(pylontech::build_frame(0x20, 2, 0x46, 0x45, "FF"))));   // 0x45 is a remote control
    CHECK(!ok("pylontech-rs485", text(pylontech::build_frame(0x20, 2, 0x46, 0x99, "FF"))));
    CHECK(!ok("pylontech-rs485", text("~junk\r")));
  }
  {
    // the battery pack system: the two frames of the public guide (the request frames are copied from its examples) and nothing else
    const std::string analog = pylontech::build_frame(0x20, 0x12, 0x46, 0x61, ""), alarm = pylontech::build_frame(0x20, 0x12, 0x46, 0x62, "");
    CHECK(analog == "~201246610000FDAA\r" && alarm == "~201246620000FDA9\r");
    CHECK(ok("pylontech-system", text(analog)) && ok("pylontech-system", text(alarm)));
    CHECK(!ok("pylontech-system", text(pylontech::build_frame(0x20, 0x12, 0x46, 0x64, ""))));   // 0x64 shuts the system down
    CHECK(!ok("pylontech-system", text(pylontech::build_frame(0x20, 0x12, 0x46, 0x63, "00"))));
    CHECK(!ok("pylontech-system", text(pylontech::build_frame(0x20, 0x12, 0x46, 0x42, ""))));
    // the answer of the guide's example to 0x62: four bytes of zeros
    pylontech::Frame frame;
    CHECK(pylontech::parse_frame("~2012460080080000000FC21\r", frame) == false);   // a made-up checksum is refused
    const std::uint8_t quiet[4] = {0, 0, 0, 0};
    std::vector<Fault> none;
    faults::pylontech_system_word(quiet, none);
    CHECK(none.empty());
    const std::uint8_t some[4] = {0x80, 0x40, 0x10, 0x28};   // pack voltage high (alarm), charge over current (alarm), cell under voltage (protection), discharge over current and system failure (protection)
    std::vector<Fault> list;
    faults::pylontech_system_word(some, list);
    BatteryReading r;
    r.faults = list;
    CHECK(list.size() == 5 && has_fault(r, "pack_over_voltage") && has_fault(r, "charge_over_current") && has_fault(r, "cell_under_voltage") && has_fault(r, "discharge_over_current") && has_fault(r, "other"));
    for (const Fault& f : list) CHECK(fault_key_known(f.key) && (f.raw.rfind("alarm", 0) == 0 ? f.severity == Severity::kAlarm : f.severity == Severity::kFault));
  }
  for (const ProtocolInfo& p : kProtocols) CHECK(!p.verified);   // nothing is verified on a unit yet

  // ---- the thresholds file ----
  {
    Thresholds t;
    std::vector<std::string> problems;
    CHECK(load_thresholds(default_thresholds_json(), t, &problems) && problems.empty());
    CHECK(t.cell_low_warn_v == Thresholds().cell_low_warn_v && t.cycles_bad == 6000);
    CHECK(load_thresholds(default_thresholds_json("nmc"), t, &problems) && t.profile == "nmc" && t.cell_high_warn_v > 4.1 && t.cycles_bad == 1500);
    for (const ThresholdParam& p : kThresholdParams) CHECK(default_thresholds_json().find(std::string("\"") + p.name + "\"") != std::string::npos);
    problems.clear();
    CHECK(!load_thresholds("{\"cell_low_warn_v\": 0.1}", t, &problems) && problems.size() == 1 && problems[0] == "range:cell_low_warn_v" && t.cell_low_warn_v == Thresholds().cell_low_warn_v);
    problems.clear();
    CHECK(!load_thresholds("{\"no_such_key\": 1, \"spread_warn_v\": 0.07}", t, &problems) && problems[0] == "unknown:no_such_key" && t.spread_warn_v == 0.07);
    problems.clear();
    CHECK(!load_thresholds("{\"cycles_warn\": 9000, \"cycles_bad\": 100}", t, &problems) && problems[0] == "order:cycles" && t.cycles_warn == 3000 && t.cycles_bad == 6000);
    problems.clear();
    CHECK(!load_thresholds("{\"cell_low_warn_v\": \"2.9\"}", t, &problems) && problems[0] == "range:cell_low_warn_v");
    problems.clear();
    CHECK(!load_thresholds("this is not json", t, &problems) && problems[0] == "not_json" && t.profile == "lfp");
    problems.clear();
    CHECK(!load_thresholds("{\"profile\": \"gel\"}", t, &problems) && problems[0] == "profile");
    CHECK(!load_thresholds("[1,2]", t, nullptr));
    CHECK(load_thresholds("{\"profile\":\"nmc\",\"cycles_bad\":2000}", t, nullptr) && t.cycles_bad == 2000 && t.cycles_warn == 800);   // a key of the file wins over the profile
    CHECK(load_thresholds("{}", t, nullptr) && t.profile == "lfp");
  }

  // ---- the evaluation of a battery ----
  const Thresholds lfp;
  {
    Evaluation good = evaluate(from_pack(sim::good_pack()), lfp);
    CHECK(good.verdict == Verdict::kGood && good.score == 100 && good.enough_data && good.reasons.empty());
    Evaluation unbalanced = evaluate(from_pack(sim::unbalanced_pack()), lfp);
    CHECK(unbalanced.verdict == Verdict::kBad && has_reason(unbalanced, "cell_spread") && !has_reason(unbalanced, "cell_low"));
    Evaluation worn = evaluate(from_pack(sim::worn_pack()), lfp);
    CHECK(worn.verdict == Verdict::kBad && has_reason(worn, "cycles_high") && has_reason(worn, "capacity_low"));
    Evaluation hot = evaluate(from_pack(sim::hot_pack()), lfp);
    CHECK(hot.verdict == Verdict::kBad && has_reason(hot, "temp_high") && has_reason(hot, "temp_spread"));
    // the limits really come from the file
    Thresholds loose;
    load_thresholds("{\"spread_warn_v\":0.5,\"spread_bad_v\":0.9,\"cell_low_warn_v\":2.5,\"cell_low_bad_v\":2.0}", loose, nullptr);
    CHECK(evaluate(from_pack(sim::unbalanced_pack()), loose).verdict == Verdict::kGood);
  }
  {
    sim::Pack p;
    p.cells_mv[2] = 3380;   // a spread of 0.08 V
    BatteryReading light = from_pack(p);
    light.current_a = -5;
    CHECK(has_reason(evaluate(light, lfp), "cell_spread") && evaluate(light, lfp).verdict == Verdict::kDoubtful);
    light.current_a = -30;   // under load the same spread is let through (the limit is doubled)
    CHECK(!has_reason(evaluate(light, lfp), "cell_spread"));
    // cold: only a danger while charging
    BatteryReading cold = from_pack(sim::good_pack());
    cold.temps_c = {1.0, 2.0};
    cold.current_a = -5;
    CHECK(!has_reason(evaluate(cold, lfp), "temp_low"));
    cold.current_a = 8;
    CHECK(has_reason(evaluate(cold, lfp), "temp_low") && evaluate(cold, lfp).verdict == Verdict::kDoubtful);
    // a cell that reads 0 V and one missing
    BatteryReading broken = from_pack(sim::good_pack());
    broken.cells_v[3] = 0;
    broken.cells_expected = 17;
    Evaluation e = evaluate(broken, lfp);
    CHECK(has_reason(e, "cell_unread") && has_reason(e, "cells_missing") && e.verdict == Verdict::kDoubtful);
    // health the battery says of itself
    BatteryReading health = from_pack(sim::good_pack());
    health.soh_percent = 60;
    CHECK(evaluate(health, lfp).verdict == Verdict::kBad);
    health.soh_percent = 78;
    CHECK(evaluate(health, lfp).verdict == Verdict::kDoubtful);
    health.soh_percent = 95;
    CHECK(evaluate(health, lfp).verdict == Verdict::kGood);
    // history counters
    BatteryReading history = from_pack(sim::good_pack());
    history.history_events = 50;
    CHECK(has_reason(evaluate(history, lfp), "history_events") && evaluate(history, lfp).verdict == Verdict::kDoubtful);
    history.history_events = 500;
    CHECK(evaluate(history, lfp).verdict == Verdict::kBad);
    // the switches open with no fault told
    BatteryReading mos = from_pack(sim::good_pack());
    mos.charge_mos = 0;
    CHECK(has_reason(evaluate(mos, lfp), "switch_open"));
    // a battery that cannot list its faults says so, and the verdict stays what the figures say
    BatteryReading blind = from_pack(sim::good_pack());
    blind.faults_read = false;
    Evaluation b = evaluate(blind, lfp);
    CHECK(has_reason(b, "faults_unknown") && b.verdict == Verdict::kGood);
    // nothing read
    CHECK(evaluate(BatteryReading(), lfp).verdict == Verdict::kDoubtful && !evaluate(BatteryReading(), lfp).enough_data);
    BatteryReading empty;
    empty.valid = true;
    CHECK(!evaluate(empty, lfp).enough_data && evaluate(empty, lfp).verdict == Verdict::kDoubtful && has_reason(evaluate(empty, lfp), "no_data"));
  }
  {
    // the profile "auto" tells lithium-ion cells from iron phosphate ones
    BatteryReading nmc = from_pack(sim::good_pack());
    for (double& v : nmc.cells_v) v = 3.95;
    CHECK(has_reason(evaluate(nmc, lfp), "cell_high") && evaluate(nmc, lfp).verdict == Verdict::kBad);
    Thresholds automatic;
    load_thresholds("{\"profile\":\"auto\"}", automatic, nullptr);
    CHECK(evaluate(nmc, automatic).verdict == Verdict::kGood);
    BatteryReading iron = from_pack(sim::good_pack());
    iron.cells_v[0] = 3.75;
    CHECK(has_reason(evaluate(iron, automatic), "cell_high"));
  }
  {
    // resistance, from two readings at different currents
    CHECK(!known(estimate_resistance_mohm(52.0, -5, 51.9, -8, 10)));   // the step is too small to say
    const double r = estimate_resistance_mohm(52.4, -10, 51.2, -70, 10);   // 1.2 V for 60 A: 20 mOhm
    CHECK(r > 19.9 && r < 20.1);
    BatteryReading res = from_pack(sim::good_pack());
    res.resistance_mohm = 16 * 1.0;   // 1 mOhm a cell for a 100 Ah cell: fine
    CHECK(!has_reason(evaluate(res, lfp), "resistance_high"));
    res.resistance_mohm = 16 * 2.0;
    CHECK(has_reason(evaluate(res, lfp), "resistance_high") && evaluate(res, lfp).verdict == Verdict::kDoubtful);
    res.resistance_mohm = 16 * 4.0;
    CHECK(evaluate(res, lfp).verdict == Verdict::kBad);
    res.rated_ah = 200;   // a 200 Ah cell is expected to have half the resistance: 1 mOhm of it counts as 2 of a 100 Ah cell
    res.resistance_mohm = 16 * 0.6;   // 1.2 mOhm of a 100 Ah cell: fine
    CHECK(!has_reason(evaluate(res, lfp), "resistance_high"));
    res.resistance_mohm = 16 * 1.0;   // 2 mOhm of a 100 Ah cell
    CHECK(has_reason(evaluate(res, lfp), "resistance_high"));
  }

  // ---- the fault words ----
  {
    std::vector<Fault> list;
    const std::uint8_t none[7] = {0, 0, 0, 0, 0, 0, 0};
    faults::daly_word(none, list);
    CHECK(list.empty());
    const std::uint8_t some[7] = {0x01, 0x08, 0x04, 0x00, 0x01, 0x00, 0x04};   // cell high L1, charge temp low L2, discharge over current L1, mos temp, short circuit
    faults::daly_word(some, list);
    BatteryReading r;
    r.faults = list;
    CHECK(has_fault(r, "cell_over_voltage") && has_fault(r, "charge_under_temp") && has_fault(r, "discharge_over_current") && has_fault(r, "mos_over_temp") && has_fault(r, "short_circuit"));
    for (const Fault& f : list) {
      CHECK(fault_key_known(f.key));
      if (f.key == "cell_over_voltage") CHECK(f.severity == Severity::kWarning);
      if (f.key == "charge_under_temp") CHECK(f.severity == Severity::kFault);
    }
    std::vector<Fault> jbd_list;
    faults::jbd_word(0x0402, jbd_list);   // cell under voltage and short circuit
    CHECK(jbd_list.size() == 2 && jbd_list[0].key == "cell_under_voltage" && jbd_list[1].key == "short_circuit" && jbd_list[1].severity == Severity::kFault);
    std::vector<Fault> jk_list;
    faults::jk_word(0x0881, jk_list);   // low capacity, cell voltage difference... bit 7 and bit 11
    CHECK(jk_list.size() == 3 && jk_list[0].key == "soc_low");
    for (const Fault& f : jk_list) CHECK(fault_key_known(f.key));
    std::vector<Fault> inv;
    faults::inverter_word("line_fail", inv);
    faults::inverter_word("fan_locked", inv);
    faults::inverter_word("fault_bit_9", inv);
    CHECK(inv.size() == 3 && inv[0].key == "grid_loss" && inv[1].severity == Severity::kFault && inv[2].key == "other" && inv[2].raw == "fault_bit_9");
    for (const char* key : kFaultKeys) CHECK(fault_key_known(key));
    CHECK(!fault_key_known("nonsense"));
  }

  // ---- CAN ----
  {
    PylontechCan can;
    CHECK(!can.complete());
    for (const CanFrame& f : sim::pylontech_can(52.8, 12.5, 81, 97, 24.5)) can.take(f);
    CHECK(can.complete() && can.has_flags());
    BatteryReading r = can.reading();
    CHECK(r.valid && r.protocol == "pylontech-can" && r.model == "PYLON" && r.soc_percent == 81 && r.soh_percent == 97 && r.faults_read && r.faults.empty());
    CHECK(r.pack_v > 52.79 && r.pack_v < 52.81 && r.current_a > 12.49 && r.current_a < 12.51 && r.temps_c.size() == 1 && r.temps_c[0] > 24.4 && r.temps_c[0] < 24.6);
    CHECK(r.charge_mos == 1 && r.discharge_mos == 1 && r.modules == 1);
    CHECK(can.charge_v_limit() > 53.9 && can.charge_v_limit() < 54.1);
    PylontechCan faulted;
    for (const CanFrame& f : sim::pylontech_can(44.1, -30.0, 4, 90, -3.0, 0x0004 | 0x0080, 0x0800)) faulted.take(f);   // protect: low voltage and discharge over current; alarm: charge high current... byte 3
    BatteryReading rf = faulted.reading();
    CHECK(has_fault(rf, "pack_under_voltage") && has_fault(rf, "discharge_over_current"));
    CHECK(evaluate(rf, lfp).verdict == Verdict::kBad);
    // frames that are not for us, extended, remote or too short change nothing
    PylontechCan ignoring;
    CanFrame odd;
    odd.id = 0x356; odd.length = 6; odd.extended = true;
    ignoring.take(odd);
    odd.extended = false; odd.remote = true;
    ignoring.take(odd);
    odd.remote = false; odd.length = 3;
    ignoring.take(odd);
    odd.id = 0x123; odd.length = 8;
    ignoring.take(odd);
    CHECK(!ignoring.complete() && !ignoring.reading().valid);
  }

  // ---- the report ----
  {
    const Words words = [](const char* key) { return std::string("<") + key + ">"; };
    BatteryReading r = from_pack(sim::unbalanced_pack());
    r.model = "TEST-48";
    r.faults.push_back({"cell_under_voltage", Severity::kFault, "PUV"});
    const Evaluation e = evaluate(r, lfp);
    const std::string t = report_text(r, e, "2026-01-01 10:00", words);
    CHECK(t.find("<tester_title_battery>") == 0 && t.find("<vd_bad>") != std::string::npos && t.find("TEST-48") != std::string::npos);
    CHECK(t.find("[!!] <rs_cell_spread>") != std::string::npos && t.find("<ft_cell_under_voltage> (PUV)") != std::string::npos);
    CHECK(t.find("3.050") != std::string::npos);   // the measured value
    const std::string good = report_text(from_pack(sim::good_pack()), evaluate(from_pack(sim::good_pack()), lfp), "x", words);
    CHECK(good.find("<rp_none>") != std::string::npos && good.find("<vd_good>") != std::string::npos);
    json::Value doc;
    CHECK(json::parse(report_json(r, e, lfp, "2026-01-01 10:00"), doc) && doc.is_object());
    CHECK(doc.string_or("verdict", "") == "bad" && doc.string_or("kind", "") == "battery" && doc.get("reasons") != nullptr && doc.get("reasons")->is_array() && !doc.get("reasons")->items.empty());
    CHECK(doc.get("reading") != nullptr && doc.get("reading")->get("cells_v") != nullptr && doc.get("reading")->get("cells_v")->items.size() == 16);
    CHECK(doc.get("faults") != nullptr && doc.get("faults")->items.size() == 1 && doc.bool_or("faults_read", false));
    InverterReading inv;
    inv.valid = true;
    inv.protocol = "voltronic-pi30";
    inv.mode = "line";
    inv.grid_v = 150; inv.grid_hz = 50; inv.out_v = 230; inv.load_percent = 97; inv.battery_v = 51; inv.temp_c = 40;
    inv.faults_read = true;
    faults::inverter_word("overload", inv.faults);
    const Evaluation ei = evaluate(inv, lfp);
    CHECK(ei.verdict == Verdict::kBad && has_reason(ei, "grid_voltage") && has_reason(ei, "load_high") && has_reason(ei, "fault"));
    const std::string it = report_text(inv, ei, "x", words);
    CHECK(it.find("<tester_title_inverter>") == 0 && it.find("<ft_overload>") != std::string::npos);
    CHECK(json::parse(report_json(inv, ei, lfp, "x"), doc) && doc.string_or("kind", "") == "inverter" && doc.get("reading")->number_or("grid_v", 0) == 150);
  }
  {
    // the inverter evaluation: a good one, one running on its battery (the grid is not judged) and one that says fault
    InverterReading inv;
    inv.valid = true;
    inv.mode = "battery";
    inv.grid_v = 0; inv.grid_hz = 0; inv.out_v = 230.4; inv.out_hz = 50; inv.load_percent = 30; inv.battery_v = 51.2; inv.temp_c = 45;
    inv.faults_read = true;
    CHECK(evaluate(inv, lfp).verdict == Verdict::kGood);
    inv.mode = "line";
    inv.grid_v = 231; inv.grid_hz = 50.0;
    CHECK(evaluate(inv, lfp).verdict == Verdict::kGood);
    inv.battery_v = 45.0;
    CHECK(evaluate(inv, lfp).verdict == Verdict::kDoubtful);
    inv.battery_v = 43.0;
    CHECK(evaluate(inv, lfp).verdict == Verdict::kBad);
    inv.battery_v = 51; inv.mode = "fault";
    CHECK(has_reason(evaluate(inv, lfp), "mode_fault") && evaluate(inv, lfp).verdict == Verdict::kBad);
    CHECK(evaluate(InverterReading(), lfp).verdict == Verdict::kDoubtful);
  }

  // ---- every word the checker can say has its text in the eight languages ----
  {
    using armor::solarhmi::text::known_key;
    for (const char* key : kFaultKeys) CHECK(known_key(std::string("ft_") + key));
    for (const char* key : {"no_data", "cell_low", "cell_high", "cell_spread", "cells_missing", "cell_unread", "soh_low", "capacity_low", "cycles_high", "history_events", "temp_high", "temp_low",
                            "temp_spread", "mos_temp_high", "resistance_high", "switch_open", "faults_unknown", "grid_voltage", "grid_frequency", "output_voltage", "load_high",
                            "battery_voltage_low", "battery_voltage_high", "mode_fault", "pack_low", "pack_high"})
      CHECK(known_key(std::string("rs_") + key));
    for (const char* key : {"good", "doubtful", "bad"}) CHECK(known_key(std::string("vd_") + key));
    for (const char* code : {"not_armed", "unknown_protocol", "port_unavailable", "refused_by_gate", "write_failed", "total_timeout", "timeout", "crc", "nak", "format", "no_reading", "no_frames", "failed"})
      CHECK(known_key(std::string("tester_err_") + code));
    for (const char* key : {"tester_entry", "tester_title_battery", "tester_title_inverter", "tester_warning_title", "tester_warning", "tester_arm", "tester_kind_battery", "tester_kind_inverter",
                            "tester_port", "tester_protocol", "tester_address", "tester_start", "tester_stop", "tester_report", "tester_save", "tester_saved", "tester_simulated", "tester_status_idle",
                            "tester_status_reading", "tester_status_done", "tester_status_failed", "tester_asked", "tester_attempt", "tester_help", "rp_when", "rp_protocol", "rp_verdict", "rp_model",
                            "rp_serial", "rp_firmware", "rp_soh", "rp_capacity", "rp_cycles", "rp_cells", "rp_reasons", "rp_none", "rp_fault_log", "rp_mode", "rp_grid", "rp_output", "rp_load",
                            "rp_pv", "rp_battery", "rp_faults", "back", "voltage", "current", "soc", "min", "max", "temperature"})
      CHECK(known_key(key));
    // every reason that the evaluation of the made-up packs and inverters gives is a key with a text
    for (const sim::Pack& p : {sim::good_pack(), sim::unbalanced_pack(), sim::worn_pack(), sim::hot_pack()})
      for (const Reason& r : evaluate(from_pack(p), lfp).reasons) CHECK(r.key == "fault" || known_key("rs_" + r.key));
    // the protocols are told by their names, and the names are plain (the screen draws them in every language)
    for (const ProtocolInfo& p : kProtocols) { CHECK(std::string(p.name).size() > 3); CHECK(protocol(p.key) == &p); }
  }

  // ---- the makes and models ----
  {
    for (const Equipment& e : kEquipment) {
      CHECK(protocol(e.protocol) != nullptr && std::string(e.brand).size() > 1 && std::string(e.model).size() > 1);
    }
    CHECK(equipment_count(Kind::kBattery) + equipment_count(Kind::kInverter) == kEquipmentCount);
    CHECK(equipment_count(Kind::kBattery) >= 12 && equipment_count(Kind::kInverter) >= 12);
    for (std::size_t n = 0; n < equipment_count(Kind::kInverter); ++n) CHECK(protocol(kEquipment[equipment_index(Kind::kInverter, n)].protocol)->kind == Kind::kInverter);
    CHECK(equipment_index(Kind::kBattery, 999) == kEquipmentCount);
    // every protocol can be chosen by some make
    for (const ProtocolInfo& p : kProtocols) {
      bool listed = false;
      for (const Equipment& e : kEquipment) listed = listed || std::string(e.protocol) == p.key;
      CHECK(listed || std::string(p.key) == "modbus-table");
    }
    for (const char* key : {"tester_entry_battery", "tester_entry_inverter", "tester_brand", "tester_community", "tester_documented"}) CHECK(armor::solarhmi::text::known_key(key));
    // the five lists: each one narrows the next, the usual value comes first and nothing that is not admitted is kept
    for (const Kind k : {Kind::kBattery, Kind::kInverter}) {
      std::size_t seen = 0;
      for (const std::string_view brand : choice::brands(k)) {
        for (const std::size_t i : choice::models(k, brand)) {
          ++seen;
          const choice::Choice usual = choice::usual(i);
          CHECK(std::string(choice::protocols(i)[0]) == kEquipment[i].protocol);
          CHECK(choice::ports(usual.protocol)[0] == usual.port && choice::speeds(usual.protocol)[0] == usual.baud);
          for (const char* key : choice::protocols(i)) CHECK(protocol(key)->kind == k);
          const choice::Choice back = choice::parse(k, choice::serialize(usual));
          CHECK(back.equipment == i && std::string(back.protocol) == usual.protocol && back.port == usual.port && back.baud == usual.baud);
          CHECK(choice::serialize(usual).size() < 200);
        }
      }
      CHECK(seen == equipment_count(k));
      CHECK(choice::parse(k, "").equipment == equipment_index(k, 0) && choice::parse(k, "no|such|unit|at|all").equipment == equipment_index(k, 0));
    }
    {
      const choice::Choice smg = choice::parse(Kind::kInverter, "Easun / ISolar|SMG II|modbus-smg2|rs232|19200");
      CHECK(smg.port == Port::kRs232 && smg.baud == 19200);
      const choice::Choice odd = choice::parse(Kind::kInverter, "Easun / ISolar|SMG II|modbus-smg2|can|12345");
      CHECK(odd.port == Port::kRs485 && odd.baud == 9600);
      CHECK(choice::unverified(Kind::kInverter, "Easun") && !choice::unverified(Kind::kInverter, "Victron"));
      CHECK(!choice::admits_port("pylontech-can", Port::kRs485) && !choice::admits_speed("voltronic-pi30", 9600) && choice::speeds("pylontech-can").size() == 1);
    }
    for (const char* key : {"tester_make", "tester_model", "tester_port", "tester_speed", "tester_needs_adapter"}) CHECK(armor::solarhmi::text::known_key(key));
    // PI30 MAX and PI17: only their reading questions; no setting word passes
    {
      sim::Bytes b;
      CHECK(voltronic::build_command("QPIGS2", b) && ok("voltronic-pi30max", b));
      for (const char* c : {"GS", "PS", "MOD", "WS"}) { CHECK(voltronic::pi17::build_command(c, b) && ok("voltronic-pi17", b) && !ok("voltronic-pi30", b)); }
      CHECK(voltronic::pi17::build_command("ID", b) && !ok("voltronic-pi17", b));
      for (const char* setting : {"^S005LON1\r", "^P005PIRI\r", "POP02\r", "PCP00\r"}) {
        const std::string s(setting);
        const sim::Bytes frame(s.begin(), s.end());
        CHECK(!ok("voltronic-pi17", frame) && !ok("voltronic-pi30max", frame));
      }
      CHECK(!ok("modbus-growatt", sim::Bytes{0x01, 0x06, 0x00, 0x00, 0x00, 0x01, 0x48, 0x0A}));
    }
    // the new requests of the gate, and what stays out
    namespace ant = ::armor::solar::ant;
    CHECK(ok("ant", ant::request(ant::Protocol::kOld)) && ok("ant", ant::request(ant::Protocol::kNew)));
    CHECK(!ok("ant", Bytes{0xAA, 0x55, 0x90, 0x00, 0x00, 0x90}) && !ok("ant", Bytes{0x5A, 0x5A, 0x00, 0x00, 0x01, 0x02}));
    CHECK(ok("voltronic-pi00", text(std::string("QPIGS") + static_cast<char>(13))) && !ok("voltronic-pi00", text(std::string("POP02") + static_cast<char>(13))));
    Bytes q;
    voltronic::build_command("QPIGS", q);
    CHECK(ok("voltronic-pi41", q) && ok("voltronic-pi34", q) && ok("voltronic-revo", q) && !ok("voltronic-pi00", q));
  }

  // ---- Pylontech 0x44, the layout of the maker's V3.3 document ----
  {
    // flag, command, 15 cells (cell 2 below, cell 3 above), 5 temperatures (the first above), charge current, module voltage (below), discharge current, status 1..5
    const std::string info = std::string("0002") + "0F" + "000102" + std::string(24, '0') + "05" + "02" + std::string(8, '0') + "00" + "01" + "00" + "10" + "06" + "00" + "00" + "80";
    BatteryReading r;
    CHECK(faults::pylontech_alarm_info(info, r) && r.faults_read && r.charge_mos == 1 && r.discharge_mos == 1);
    CHECK(has_fault(r, "cell_under_voltage") && has_fault(r, "cell_over_voltage") && has_fault(r, "charge_over_temp") && has_fault(r, "pack_under_voltage") && has_fault(r, "discharge_over_current"));
    bool cell16 = false;
    for (const Fault& f : r.faults) cell16 = cell16 || f.raw == "cell 16 judged abnormal";
    CHECK(cell16);
    BatteryReading untouched;
    CHECK(!faults::pylontech_alarm_info(info.substr(0, info.size() - 2), untouched) && !faults::pylontech_alarm_info(info + "00", untouched) && !untouched.faults_read);
    CHECK(!faults::pylontech_alarm_info("00020199", untouched));
  }

  {
    // chemistries and the nominal voltage: LTO, lead-acid and a 12 or 24 V system
    Thresholds t;
    std::vector<std::string> problems;
    CHECK(load_thresholds(default_thresholds_json("lto"), t, &problems) && problems.empty() && t.profile == "lto" && t.cell_high_bad_v < 3.0 && t.cycles_bad == 25000);
    CHECK(load_thresholds(default_thresholds_json("lead"), t, &problems) && t.profile == "lead" && t.cell_low_bad_v == 1.80);
    problems.clear();
    CHECK(load_thresholds("{\"profile\": \"lfp\", \"nominal_v\": 24}", t, &problems) && t.nominal_v == 24);
    problems.clear();
    CHECK(!load_thresholds("{\"nominal_v\": 36}", t, &problems) && problems.size() == 1 && problems[0] == "range:nominal_v" && t.nominal_v == 0);
    problems.clear();
    CHECK(!load_thresholds("{\"profile\": \"nicd\"}", t, &problems) && problems[0] == "profile");

    // a healthy LTO pack of 21 cells at 2.4 V is good with the LTO limits, and bad with those of iron phosphate
    BatteryReading lto;
    lto.valid = true;
    lto.faults_read = true;
    lto.cells_v.assign(21, 2.40);
    lto.pack_v = 21 * 2.40;
    lto.temps_c = {24, 25};
    lto.current_a = 2;
    Thresholds lto_t;
    apply_profile(lto_t, "lto");
    CHECK(evaluate(lto, lto_t).verdict == Verdict::kGood);
    CHECK(evaluate(lto, Thresholds()).verdict == Verdict::kBad && has_reason(evaluate(lto, Thresholds()), "cell_low"));

    // lead-acid: only the total voltage, against 2 V cells; the block's voltage is told by the reading when it is not set
    BatteryReading lead;
    lead.valid = true;
    lead.faults_read = true;
    lead.pack_v = 12.7;
    lead.temps_c = {22};
    Thresholds lead_t;
    apply_profile(lead_t, "lead");
    CHECK(pack_series(lead, lead_t) == 6);
    CHECK(evaluate(lead, lead_t).verdict == Verdict::kGood);
    lead.pack_v = 10.6;
    CHECK(evaluate(lead, lead_t).verdict == Verdict::kBad && has_reason(evaluate(lead, lead_t), "pack_low"));
    lead.pack_v = 25.4;
    CHECK(pack_series(lead, lead_t) == 12 && evaluate(lead, lead_t).verdict == Verdict::kGood);
    lead.pack_v = 52.0;
    lead_t.nominal_v = 48;
    CHECK(pack_series(lead, lead_t) == 24 && evaluate(lead, lead_t).verdict == Verdict::kGood);
    lead.pack_v = 61.0;
    CHECK(has_reason(evaluate(lead, lead_t), "pack_high"));

    // a lithium pack whose cells are not read: judged by its total over the cells it says it has; with nothing to count by, not judged
    BatteryReading lfp;
    lfp.valid = true;
    lfp.faults_read = true;
    lfp.pack_v = 40.0;
    lfp.cells_expected = 16;
    CHECK(has_reason(evaluate(lfp, Thresholds()), "pack_low"));
    lfp.cells_expected = -1;
    CHECK(!has_reason(evaluate(lfp, Thresholds()), "pack_low"));
    Thresholds lfp48;
    lfp48.nominal_v = 48;
    CHECK(pack_series(lfp, lfp48) == 15 && has_reason(evaluate(lfp, lfp48), "pack_low"));

    // the battery voltage an inverter reads, against its own nominal voltage
    InverterReading inv;
    inv.valid = true;
    inv.faults_read = true;
    inv.mode = "battery";
    inv.out_v = 230;
    inv.battery_v = 26.5;
    CHECK(evaluate(inv, Thresholds()).verdict == Verdict::kGood);   // a 24 V inverter is not judged against 46-62 V
    inv.battery_v = 21.0;
    CHECK(has_reason(evaluate(inv, Thresholds()), "battery_voltage_low"));
    inv.battery_v = 13.2;
    CHECK(evaluate(inv, Thresholds()).verdict == Verdict::kGood);
    inv.battery_v = 52.0;
    CHECK(evaluate(inv, Thresholds()).verdict == Verdict::kGood);   // 48 V as before
    inv.battery_v = 43.0;
    CHECK(has_reason(evaluate(inv, Thresholds()), "battery_voltage_low"));
    Thresholds set24;
    set24.nominal_v = 24;
    inv.battery_v = 30.0;   // above a 24 V system's limits; without the setting it would be read as a low 24 V one
    CHECK(has_reason(evaluate(inv, set24), "battery_voltage_high"));
  }
  {
    // the address of a Pylontech RS485 or Dyness battery: only the chosen one is asked; a Dyness only 0x42 and 0x47
    const auto frame = [](unsigned address, unsigned cid2) { const std::string f = pylontech::build_frame(0x20, address, 0x46, cid2, "FF"); return Bytes(f.begin(), f.end()); };
    const auto may = [](const char* proto, const Bytes& b, int address) { return gate::allowed(proto, b.data(), b.size(), nullptr, address); };
    CHECK(may("pylontech-rs485", frame(2, 0x42), 2) && !may("pylontech-rs485", frame(3, 0x42), 2) && may("pylontech-rs485", frame(5, 0x44), 5));
    CHECK(may("dyness", frame(2, 0x42), 2) && may("dyness", frame(2, 0x47), 2) && !may("dyness", frame(4, 0x42), 2));
    for (unsigned cid2 : {0x44u, 0x51u, 0x92u, 0x93u, 0x94u, 0x95u, 0xE4u, 0xE5u}) CHECK(!may("dyness", frame(2, cid2), 2));
    for (unsigned cid2 : {0x94u, 0x95u, 0xE4u, 0xE5u}) CHECK(!may("pylontech-rs485", frame(2, cid2), 2));
    const Bytes to7 = TableInverterDriver::request(7, 0x03, 0x0100, 4), to8 = TableInverterDriver::request(8, 0x03, 0x0100, 4);
    CHECK(may("modbus-srne", to7, 7) && !may("modbus-srne", to8, 7) && may("modbus-srne", to8, -1));
    CHECK(usual_address("pylontech-rs485") == 2 && usual_address("dyness") == 2 && usual_address("modbus-smg2") == 1 && usual_address("jk") == 0);
    CHECK(protocol("dyness") != nullptr && protocol("dyness")->kind == Kind::kBattery && choice::admits_speed("dyness", 9600) && choice::admits_speed("dyness", 115200));
    // the reader asks the address it was given, and after 0x42 a Dyness is not asked 0x44
    auto pylon = make_driver("pylontech-rs485", 5);
    const std::vector<std::uint8_t> first = pylon->begin();
    pylontech::Frame asked;
    CHECK(pylontech::parse_frame(std::string_view(reinterpret_cast<const char*>(first.data()), first.size()), asked) && asked.address == 5 && asked.cid2 == 0x42);
    auto usual = make_driver("dyness");
    const std::vector<std::uint8_t> to_master = usual->begin();
    CHECK(pylontech::parse_frame(std::string_view(reinterpret_cast<const char*>(to_master.data()), to_master.size()), asked) && asked.address == 2);
  }

  FINISH("test_tester_core");
}
