// ARMOR-NODE-SOLAR-HMI host tests - the checker of batteries and inverters from the first byte to the verdict, against simulated units (and real console captures) on a simulated port.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <map>
#include <string>
#include <vector>

#include "ant_frames.hpp"
#include "check.hpp"
#include "pylontech_logs_real.hpp"
#include "pylontech_us2000_real.hpp"
#include "tester_eval.hpp"
#include "tester_report.hpp"
#include "tester_session.hpp"
#include "tester_sim.hpp"

using namespace armor::solarhmi::tester;
namespace json = armor::json;
using armor::solarhmi::tester::sim::Bytes;
using armor::solarhmi::tester::sim::SimLine;

namespace {
// Runs the session in steps of 20 ms of simulated time until it ends or `limit_ms` pass; returns the time at which it ended.
std::uint64_t run(Session& s, std::uint64_t limit_ms = 120000, std::uint64_t start_ms = 0) {
  std::uint64_t now = start_ms;
  while (s.state() == State::kRunning && now < start_ms + limit_ms) { now += 20; s.step(now); }
  return now;
}
SessionConfig config(const char* protocol) { SessionConfig c; c.protocol = protocol; return c; }
bool has_fault(const BatteryReading& r, const char* key) { for (const Fault& f : r.faults) if (f.key == key) return true; return false; }
bool nothing_forbidden_was_sent(const SimLine& line, const char* protocol) {
  for (const Bytes& b : line.sent) {
    if (!gate::allowed(protocol, b.data(), b.size())) return false;
    const std::string text(b.begin(), b.end());
    if (text.find("login") != std::string::npos) return false;
  }
  return true;
}
std::string crlf(const char* raw) {   // the captures are stored with LF; a console sends CR LF
  std::string out;
  for (const char* p = raw; *p; ++p) { if (*p == '\n') out += '\r'; out += *p; }
  return out;
}
}  // namespace

int main() {
  const Thresholds lfp;

  // ---- the rules of the session ----
  {
    Session s;
    SimLine line;
    line.responder = sim::daly(sim::good_pack());
    CHECK(!s.start(line, config("daly"), 0) && s.error() == "not_armed" && s.state() == State::kFailed && line.sent.empty() && line.opens == 0);   // switched off by default
    s.arm(true);
    CHECK(!s.start(line, config("no-such-protocol"), 0) && s.error() == "unknown_protocol");
    SimLine nothing;
    nothing.port_ok = false;
    CHECK(!s.start(nothing, config("daly"), 0) && s.error() == "port_unavailable");
    CHECK(s.start(line, config("daly"), 0) && s.state() == State::kRunning);
    s.stop();
    CHECK(s.state() == State::kStopped && !line.is_open);
    CHECK(s.step(100) == State::kStopped);   // a stopped session reads nothing more
    // the configuration is held within its limits
    SessionConfig wild = config("daly");
    wild.request_timeout_ms = 1; wild.retries = 99; wild.total_timeout_ms = 99999999; wild.can_listen_ms = 0;
    const SessionConfig c = clamped(wild);
    CHECK(c.request_timeout_ms == 200 && c.retries == 3 && c.total_timeout_ms == 300000 && c.can_listen_ms == 2000);
  }

  // ---- Daly ----
  {
    Session s;
    s.arm(true);
    SimLine line;
    line.responder = sim::daly(sim::good_pack());
    CHECK(s.start(line, config("daly"), 0));
    run(s);
    CHECK(s.state() == State::kDone && s.batteries().size() == 1 && !s.has_inverter());
    const BatteryReading& r = s.batteries()[0];
    CHECK(r.valid && r.cells_v.size() == 16 && r.temps_c.size() == 4 && r.soc_percent == 76 && r.cycles == 412 && r.faults_read && r.faults.empty());
    CHECK(r.pack_v > 52.7 && r.pack_v < 52.9 && r.current_a < -4.9 && r.current_a > -5.1);
    CHECK(evaluate(r, lfp).verdict == Verdict::kGood);
    CHECK(nothing_forbidden_was_sent(line, "daly") && !line.sent.empty() && line.baud == 9600 && line.opened == Port::kTtl);
    CHECK(!line.is_open);   // the port is closed when the check ends
  }
  {
    sim::Pack p = sim::good_pack();
    p.daly_fault = {0x02, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00};   // cell voltage high level 2 (a protection), a charge mos sensor fault
    Session s;
    s.arm(true);
    SimLine line;
    line.responder = sim::daly(p);
    s.start(line, config("daly-rs485"), 0);
    run(s);
    CHECK(s.state() == State::kDone && has_fault(s.batteries()[0], "cell_over_voltage") && has_fault(s.batteries()[0], "sensor_fault"));
    CHECK(evaluate(s.batteries()[0], lfp).verdict == Verdict::kBad && line.opened == Port::kRs485);
  }
  {
    // the line is bad: a checksum that fails, no answer, an answer cut short, noise before it
    for (int variant = 0; variant < 3; ++variant) {
      Session s;
      s.arm(true);
      SimLine line;
      line.responder = sim::daly(sim::good_pack());
      line.flip_checksum = variant == 0;
      line.silent = variant == 1;
      line.cut_short = variant == 2;
      SessionConfig c = config("daly");
      c.retries = 2;
      s.start(line, c, 0);
      const std::uint64_t ended = run(s);
      CHECK(s.state() == State::kFailed && s.batteries().empty() && s.attempt() == 2);
      CHECK(!s.error().empty());
      CHECK(ended < c.total_timeout_ms);                       // it gave up by itself, not by the total limit
      CHECK(variant != 1 || s.requests_sent() == 3);          // one try and two more, no more
      CHECK(!line.is_open);
    }
    Session s;
    s.arm(true);
    SimLine noisy;
    noisy.responder = sim::daly(sim::good_pack());
    noisy.noise_first = true;
    noisy.chunk = 3;   // the bytes come three at a time
    s.start(noisy, config("daly"), 0);
    run(s);
    CHECK(s.state() == State::kDone && s.batteries()[0].cells_v.size() == 16);
    // the total time is a limit too
    Session slow;
    slow.arm(true);
    SimLine quiet;
    quiet.silent = true;
    SessionConfig c = config("daly");
    c.retries = 3; c.request_timeout_ms = 5000; c.total_timeout_ms = 5000;
    slow.start(quiet, c, 0);
    run(slow);
    CHECK(slow.state() == State::kFailed && slow.error() == "total_timeout");
  }

  // ---- JBD and JK ----
  {
    sim::Pack p = sim::good_pack();
    p.jbd_protection = 0x0001 | 0x0400;   // cell over voltage and short circuit
    Session s;
    s.arm(true);
    SimLine line;
    line.responder = sim::jbd(p);
    s.start(line, config("jbd"), 0);
    run(s);
    CHECK(s.state() == State::kDone && s.batteries()[0].cells_v.size() == 16 && s.batteries()[0].firmware.empty());
    CHECK(has_fault(s.batteries()[0], "cell_over_voltage") && has_fault(s.batteries()[0], "short_circuit") && evaluate(s.batteries()[0], lfp).verdict == Verdict::kBad);
    CHECK(nothing_forbidden_was_sent(line, "jbd"));
    Session good;
    good.arm(true);
    SimLine line2;
    line2.responder = sim::jbd(sim::good_pack());
    good.start(line2, config("jbd"), 0);
    run(good);
    CHECK(good.state() == State::kDone && good.batteries()[0].faults.empty() && good.batteries()[0].faults_read && evaluate(good.batteries()[0], lfp).verdict == Verdict::kGood);
    CHECK(good.batteries()[0].soc_percent == 76 && good.batteries()[0].temps_c.size() == 4);
  }
  {
    sim::Pack p = sim::good_pack();
    p.jk_warning = 0x0080 | 0x0400;   // cell voltage difference, cell over voltage
    Session s;
    s.arm(true);
    SimLine line;
    line.responder = sim::jk(p);
    s.start(line, config("jk"), 0);
    run(s);
    CHECK(s.state() == State::kDone && s.batteries().size() == 1);
    const BatteryReading& r = s.batteries()[0];
    CHECK(r.cells_v.size() == 16 && r.soc_percent == 76 && r.cycles == 412 && r.pack_v > 52.7 && r.current_a < -4.9 && r.current_a > -5.1);
    CHECK(has_fault(r, "cell_diff_high") && has_fault(r, "cell_over_voltage") && r.faults_read);
    CHECK(line.baud == 115200 && line.opened == Port::kRs485 && line.sent.size() == 1 && nothing_forbidden_was_sent(line, "jk"));
    Session bad;
    bad.arm(true);
    SimLine cut;
    cut.responder = sim::jk(sim::good_pack());
    cut.cut_short = true;
    bad.start(cut, config("jk"), 0);
    run(bad);
    CHECK(bad.state() == State::kFailed);
    Session flipped;
    flipped.arm(true);
    SimLine crc;
    crc.responder = sim::jk(sim::good_pack());
    crc.flip_checksum = true;
    flipped.start(crc, config("jk"), 0);
    run(flipped);
    CHECK(flipped.state() == State::kFailed && flipped.error() == "crc");
  }

  // ---- the console of a Pylontech battery, from real captures ----
  {
    std::map<std::string, std::string> answers;
    answers["pwr"] = crlf(kUs2000Pwr);
    answers["bat 1"] = crlf(kUs2000Bat);
    answers["bat 2"] = crlf(kUs2000Bat);
    answers["info 1"] = crlf(kUs2000Info);
    answers["info 2"] = crlf(kUs2000Info);
    answers["stat 1"] = crlf(kRealStatWorn);
    answers["soh 1"] = crlf(kUs2000Soh);
    Session s;
    s.arm(true);
    SimLine line;
    line.responder = sim::console(answers);
    CHECK(s.start(line, config("pylontech-console"), 0));
    run(s);
    CHECK(s.state() == State::kDone && s.batteries().size() == 2 && line.opened == Port::kRs232 && line.baud == 115200);
    const BatteryReading& m1 = s.batteries()[0];
    CHECK(m1.cells_v.size() == 15 && m1.model == "US2000" && m1.rated_ah == 50 && m1.faults_read && m1.history_events > 100);
    CHECK(has_fault(m1, "pack_over_voltage"));   // the console says OV in its voltage state
    bool abnormal_cell = false;
    for (const Fault& f : m1.faults) if (f.raw.find("soh") != std::string::npos) abnormal_cell = true;
    CHECK(abnormal_cell);
    CHECK(evaluate(m1, lfp).verdict == Verdict::kBad);   // an over voltage state and a worn history
    CHECK(nothing_forbidden_was_sent(line, "pylontech-console"));
    bool saw_pwr = false, saw_bat = false;
    for (const Bytes& b : line.sent) { const std::string t(b.begin(), b.end()); saw_pwr = saw_pwr || t.find("pwr") != std::string::npos; saw_bat = saw_bat || t.find("bat 1") != std::string::npos; }
    CHECK(saw_pwr && saw_bat);
    const Words words = [](const char* key) { return std::string("<") + key + ">"; };
    const std::string report = report_text(m1, evaluate(m1, lfp), "now", words);
    CHECK(report.find("US2000") != std::string::npos && report.find("<vd_bad>") != std::string::npos);
    // a console that never answers is a failure, with the retries counted
    Session dead;
    dead.arm(true);
    SimLine mute;
    mute.silent = true;
    dead.start(mute, config("pylontech-console"), 0);
    run(dead);
    CHECK(dead.state() == State::kFailed && dead.error() == "timeout" && dead.requests_sent() == 3);
    // a console that answers something else (not found) is not read as a battery
    Session odd;
    odd.arm(true);
    SimLine other;
    other.responder = sim::console({});
    odd.start(other, config("pylontech-console"), 0);
    run(odd);
    CHECK(odd.state() == State::kFailed && odd.error() == "format");
    // the optional commands may be left unanswered: only `pwr` and `bat` known
    std::map<std::string, std::string> few;
    few["pwr"] = crlf(kUs2000Pwr);
    few["bat 1"] = crlf(kUs2000Bat);
    few["bat 2"] = crlf(kUs2000Bat);
    Session partial;
    partial.arm(true);
    SimLine thin;
    thin.responder = sim::console(few);
    partial.start(thin, config("pylontech-console"), 0);
    run(partial);
    CHECK(partial.state() == State::kDone && partial.batteries().size() == 2 && partial.batteries()[0].model.empty());
  }

  // ---- Pylontech over RS485 ----
  {
    Session s;
    s.arm(true);
    SimLine line;
    line.responder = sim::pylontech_rs485(sim::good_pack(), 2);
    s.start(line, config("pylontech-rs485"), 0);
    run(s);
    CHECK(s.state() == State::kDone && s.batteries().size() == 2 && line.opened == Port::kRs485);
    CHECK(s.batteries()[0].cells_v.size() == 16 && s.batteries()[0].cycles == 412 && s.batteries()[0].full_ah > 99 && s.batteries()[0].faults_read && s.batteries()[0].faults.empty() && s.batteries()[0].charge_mos == 1);
    CHECK(nothing_forbidden_was_sent(line, "pylontech-rs485") && line.sent.size() == 3);
    CHECK(evaluate(s.batteries()[0], lfp).verdict == Verdict::kGood);   // no fault list over this protocol is said, not hidden
    // the manual of the batteries asks for a pause of one second between two commands on the RS485
    Session paced;
    paced.arm(true);
    SimLine slow;
    slow.responder = sim::pylontech_rs485(sim::good_pack(), 1);
    paced.start(slow, config("pylontech-rs485"), 0);
    const std::uint64_t took = run(paced);
    CHECK(paced.state() == State::kDone && took >= 2000 && took < 2300);
    Session bad;
    bad.arm(true);
    SimLine flipped;
    flipped.responder = sim::pylontech_rs485(sim::good_pack(), 1);
    flipped.flip_checksum = true;
    bad.start(flipped, config("pylontech-rs485"), 0);
    run(bad);
    CHECK(bad.state() == State::kFailed && bad.error() == "crc");
  }

  // ---- the battery pack system of Pylontech (host address) ----
  {
    Session s;
    s.arm(true);
    SimLine line;
    line.responder = sim::pylontech_system(sim::good_pack());
    CHECK(s.start(line, config("pylontech-system"), 0));
    run(s);
    CHECK(s.state() == State::kDone && s.batteries().size() == 1 && line.sent.size() == 2 && nothing_forbidden_was_sent(line, "pylontech-system"));
    const BatteryReading& r = s.batteries()[0];
    CHECK(r.soc_percent == 76 && r.cycles == 452 && r.soh_percent == 96 && r.cells_v.size() == 2 && r.faults_read && r.faults.empty());
    CHECK(r.pack_v > 52.7 && r.pack_v < 52.9 && r.current_a < -4.9 && r.current_a > -5.1 && r.cell_min() > 3.29 && r.cell_max() < 3.31);
    CHECK(evaluate(r, lfp).verdict == Verdict::kGood);
    sim::Pack p = sim::good_pack();
    Session f;
    f.arm(true);
    SimLine faulty;
    faulty.responder = sim::pylontech_system(p, 0x00401000UL);   // alarm: charge over current; protection: cell under voltage
    f.start(faulty, config("pylontech-system"), 0);
    run(f);
    CHECK(f.state() == State::kDone && has_fault(f.batteries()[0], "charge_over_current") && has_fault(f.batteries()[0], "cell_under_voltage") && evaluate(f.batteries()[0], lfp).verdict == Verdict::kBad);
    // the alarm answer never comes: the reading goes out, saying that it has no fault list
    Session n;
    n.arm(true);
    SimLine half;
    const sim::Responder inner = sim::pylontech_system(sim::good_pack());
    half.responder = [inner](const Bytes& request) {
      pylontech::Frame frame;
      if (pylontech::parse_frame(std::string(request.begin(), request.end()), frame) && frame.cid2 == 0x62) return Bytes();
      return inner(request);
    };
    n.start(half, config("pylontech-system"), 0);
    run(n);
    CHECK(n.state() == State::kDone && !n.batteries()[0].faults_read);
    // another address answers: it is not ours
    Session other;
    other.arm(true);
    SimLine wrong;
    wrong.responder = sim::pylontech_system(sim::good_pack(), 0, 0x05);
    other.start(wrong, config("pylontech-system"), 0);
    run(other);
    CHECK(other.state() == State::kFailed);
  }

  // ---- ANT-BMS, from frames captured on real units (both protocols) ----
  {
    namespace ant = ::armor::solar::ant;
    Session s;
    s.arm(true);
    SimLine line;
    line.responder = [](const Bytes& request) { return request == ant::request(ant::Protocol::kOld) ? Bytes(kOld8S.begin(), kOld8S.end()) : Bytes(); };
    CHECK(s.start(line, config("ant"), 0));
    run(s);
    CHECK(s.state() == State::kDone && s.batteries().size() == 1 && s.batteries()[0].cells_v.size() == 8 && s.batteries()[0].faults_read);
    CHECK(line.opened == Port::kTtl && line.baud == 19200 && nothing_forbidden_was_sent(line, "ant"));
    // a unit of the new protocol says nothing to the old request: the next try asks in the new one
    Session n;
    n.arm(true);
    SimLine newer;
    newer.responder = [](const Bytes& request) { return request == ant::request(ant::Protocol::kNew) ? Bytes(kNew16S.begin(), kNew16S.end()) : Bytes(); };
    n.start(newer, config("ant"), 0);
    run(n);
    CHECK(n.state() == State::kDone && n.batteries()[0].cells_v.size() == 16 && newer.sent.size() == 2);
  }

  // ---- the other Voltronic dialects, with the replies the tests of the solar node use ----
  {
    const auto plain = [](const std::string& text) { Bytes b{'('}; b.insert(b.end(), text.begin(), text.end()); b.push_back(0x0D); return b; };
    struct Case { const char* key; std::string qpigs; bool crc; std::size_t questions; };
    const Case cases[] = {
        {"voltronic-pi41", "230.0 50.0 230.0 50.0 0450 0400 009 380 52.80 012 076 0035 05.2 310.4 00.00 00000 01100010 00 00 01612 000", true, 3},
        {"voltronic-pi34", "120.5 53.20 22.50 12.00 10.50 1197 +041 53.1 +025 0000 01000000", true, 1},
        {"voltronic-revo", "232.0 50.0 230.0 50.0 0161 0119 003 460 57.50 012 100 0069 0856 103.8 57.45 00420 00110110 00 00 00856", true, 2},
        {"voltronic-pi00", "231.0 001200 50.0 0005.0 230.0 000690 50.0 003.0 023 380.0 379.0 052.4 000.0 064 00400 00250 00000 210.0 190.0 000.0 041.0 0000101010", false, 3},
    };
    for (const Case& c : cases) {
      Session s;
      s.arm(true);
      SimLine line;
      line.responder = [c, plain](const Bytes& request) {
        const std::string command(request.begin(), request.end() - (c.crc ? 3 : 1));
        const std::string text = command == "QPIGS" ? c.qpigs : command == "QMOD" ? std::string("L") : std::string("000000000000000000000000000000000000");
        return c.crc ? sim::voltronic_reply(text) : plain(text);
      };
      CHECK(s.start(line, config(c.key), 0));
      run(s);
      CHECK(s.state() == State::kDone && s.has_inverter() && line.sent.size() == c.questions && nothing_forbidden_was_sent(line, c.key));
      CHECK(s.state() == State::kDone && known(s.inverter().battery_v) && s.inverter().battery_v > 40);
    }
  }

  // ---- the port and the speed chosen by the person: only what the reader admits is opened ----
  {
    Session s;
    s.arm(true);
    SimLine line;
    SessionConfig c = config("modbus-srne");
    c.port = static_cast<int>(Port::kRs232);
    c.baud = 19200;
    CHECK(s.start(line, c, 0) && line.opened == Port::kRs232 && line.baud == 19200);
    s.stop();
    Session refused;
    refused.arm(true);
    SimLine untouched;
    SessionConfig bad = config("voltronic-pi30");
    bad.baud = 9600;
    CHECK(!refused.start(untouched, bad, 0) && refused.error() == "port_unavailable" && untouched.opens == 0 && untouched.sent.empty());
  }

  // ---- PI30 MAX: the second PV input is added; a unit that refuses it is still read ----
  {
    for (const bool has_pv2 : {true, false}) {
      Session s;
      s.arm(true);
      SimLine line;
      const sim::VoltronicUnit unit;
      line.responder = [unit, has_pv2](const Bytes& request) {
        const std::string command(request.begin(), request.end() - 3);
        if (command == "QPIGS2") return sim::voltronic_reply(has_pv2 ? "03.1 327.3 01026" : "NAK");
        return sim::voltronic_reply(command == "QPIGS" ? unit.qpigs : command == "QMOD" ? unit.qmod : unit.qpiws);
      };
      CHECK(s.start(line, config("voltronic-pi30max"), 0));
      run(s);
      CHECK(s.state() == State::kDone && line.sent.size() == 4 && nothing_forbidden_was_sent(line, "voltronic-pi30max"));
      CHECK(s.state() == State::kDone && s.inverter().pv_w == (has_pv2 ? 856 + 1026 : 856));
    }
  }

  // ---- PI17: questions with no CRC, answers with it (invented figures in the layout of the maker's documents) ----
  {
    const auto reply = [](const std::string& payload) {
      const std::size_t n = payload.size() + 3;
      std::string head = "^D";
      head += static_cast<char>('0' + n / 100); head += static_cast<char>('0' + (n / 10) % 10); head += static_cast<char>('0' + n % 10);
      head += payload;
      Bytes f(head.begin(), head.end());
      const auto crc = voltronic::wire_crc(f.data(), f.size());
      f.push_back(crc[0]); f.push_back(crc[1]); f.push_back(0x0D);
      return f;
    };
    for (const bool damaged : {false, true}) {
      Session s;
      s.arm(true);
      SimLine line;
      line.responder = [reply, damaged](const Bytes& request) {
        const std::string command(request.begin() + 5, request.end() - 1);
        Bytes out = reply(command == "GS"    ? "3200,2900,0050,0040,0528,076,-00125,2300,0000,0000,5000,0010,0000,0000,2301,0000,0000,5001,0035,0000,0000,038,045,025,0"
                          : command == "PS"  ? "00900,00300,,00000,00000,00000,00000,00800,00000,00000,00800,00850,00000,00000,00850,016,1,1,1,2,2,0"
                          : command == "MOD" ? "03"
                                             : "0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0");
        if (damaged) out[9] ^= 1;
        return out;
      };
      CHECK(s.start(line, config("voltronic-pi17"), 0) && line.baud == 2400);
      run(s);
      CHECK(nothing_forbidden_was_sent(line, "voltronic-pi17"));
      if (damaged) { CHECK(s.state() == State::kFailed && s.error() == "crc"); continue; }
      CHECK(s.state() == State::kDone && line.sent.size() == 4);
      const InverterReading& r = s.inverter();
      CHECK(r.mode == "battery" && r.pv_w == 1200 && r.out_w == 800 && r.battery_v > 52.7 && r.battery_v < 52.9 && r.faults_read && r.faults.size() == 1 && !known(r.bus_v));
    }
  }

  // ---- Growatt: input registers (function 0x04); what the table does not give stays unknown ----
  {
    std::map<std::uint16_t, std::uint16_t> registers = {{0, 1}, {1, 0}, {2, 12000}, {3, 3105}, {35, 1}, {36, 0}, {37, 5001}, {38, 2304}, {93, 415}};
    Session s;
    s.arm(true);
    SimLine line;
    line.responder = sim::modbus(registers);
    CHECK(s.start(line, config("modbus-growatt"), 0) && line.baud == 9600);
    run(s);
    CHECK(s.state() == State::kDone && nothing_forbidden_was_sent(line, "modbus-growatt"));
    for (const Bytes& b : line.sent) CHECK(b[1] == 0x04);
    const InverterReading& r = s.inverter();
    CHECK(r.mode == "line" && r.pv_w > 1199.9 && r.pv_w < 1200.1 && r.out_w > 6553.5 && r.out_w < 6553.7 && r.grid_v > 230.3 && r.grid_v < 230.5 && r.temp_c > 41.4 && r.temp_c < 41.6);
    CHECK(!known(r.battery_v) && !known(r.out_v) && r.battery_percent == -1 && !r.faults_read);
  }

  // ---- CAN: listen only ----
  {
    Session s;
    s.arm(true);
    SimLine line;
    line.can = sim::pylontech_can(53.2, -8.0, 64, 96, 27.0);
    CHECK(s.start(line, config("pylontech-can"), 0) && line.opened == Port::kCan && line.baud == 500);
    run(s);
    CHECK(s.state() == State::kDone && s.batteries().size() == 1 && s.batteries()[0].soc_percent == 64 && line.sent.empty());   // nothing was ever transmitted
    CHECK(evaluate(s.batteries()[0], lfp).verdict == Verdict::kGood);
    Session silent;
    silent.arm(true);
    SimLine nobody;
    silent.start(nobody, config("pylontech-can"), 0);
    const std::uint64_t ended = run(silent);
    CHECK(silent.state() == State::kFailed && silent.error() == "no_frames" && ended >= 8000 && ended < 9000 && nobody.sent.empty());
    Session half;
    half.arm(true);
    SimLine partial;
    partial.can = sim::pylontech_can(53.2, -8.0, 64, 96, 27.0);
    partial.can.erase(partial.can.begin() + 2);   // the frame with the voltage never comes
    half.start(partial, config("pylontech-can"), 0);
    run(half);
    CHECK(half.state() == State::kFailed);
  }

  // ---- inverters ----
  {
    sim::VoltronicUnit unit;
    Session s;
    s.arm(true);
    SimLine line;
    line.responder = sim::voltronic_pi30(unit);
    s.start(line, config("voltronic-pi30"), 0);
    run(s);
    CHECK(s.state() == State::kDone && s.has_inverter() && s.batteries().empty());
    const InverterReading& r = s.inverter();
    CHECK(r.mode == "battery" && r.out_v > 229 && r.out_v < 231 && r.battery_v > 57 && r.battery_v < 58 && r.faults_read && r.faults.empty());
    CHECK(evaluate(r, lfp).verdict == Verdict::kGood);
    CHECK(line.opened == Port::kRs232 && line.baud == 2400 && line.sent.size() == 3 && nothing_forbidden_was_sent(line, "voltronic-pi30"));
    unit.qpiws = "010000000000000000000000000000000000";   // the second flag: an inverter fault
    unit.qmod = "F";
    Session f;
    f.arm(true);
    SimLine line2;
    line2.responder = sim::voltronic_pi30(unit);
    f.start(line2, config("voltronic-pi30"), 0);
    run(f);
    CHECK(f.state() == State::kDone && f.inverter().mode == "fault");
    bool inverter_fault = false;
    for (const Fault& x : f.inverter().faults) if (x.key == "inverter_fault" && x.severity == Severity::kFault) inverter_fault = true;
    CHECK(inverter_fault && evaluate(f.inverter(), lfp).verdict == Verdict::kBad);
    Session nak;
    nak.arm(true);
    SimLine refuses;
    refuses.responder = [](const Bytes&) { return sim::voltronic_reply("NAK"); };
    nak.start(refuses, config("voltronic-pi30"), 0);
    run(nak);
    CHECK(nak.state() == State::kFailed && nak.error() == "nak");
    Session crc;
    crc.arm(true);
    SimLine damaged;
    damaged.responder = sim::voltronic_pi30(sim::VoltronicUnit());
    damaged.flip_checksum = true;
    crc.start(damaged, config("voltronic-pi30"), 0);
    run(crc);
    CHECK(crc.state() == State::kFailed && crc.error() == "crc");
  }
  {
    // Modbus from a table (the community map of Deye / Sunsynk): only function 0x03 reads go out
    std::map<std::uint16_t, std::uint16_t> regs = {{63, 5000}, {90, 1450}, {103, 0}, {104, 0x0002}, {105, 0}, {106, 0}, {109, 2900}, {150, 2305}, {154, 2300}, {175, 850},
                                                    {183, 5120}, {184, 83}, {186, 1200}, {191, 100}, {500, 2}};
    Session s;
    s.arm(true);
    SimLine line;
    line.responder = sim::modbus(regs);
    s.start(line, config("modbus-table"), 0);
    run(s);
    CHECK(s.state() == State::kDone && s.has_inverter());
    const InverterReading& r = s.inverter();
    CHECK(r.grid_v > 230 && r.grid_v < 231 && r.grid_hz > 49.9 && r.grid_hz < 50.1 && r.out_w == 850 && r.battery_percent == 83 && r.pv_w == 1200 && r.battery_v > 51 && r.battery_v < 51.3);
    CHECK(r.temp_c > 44.9 && r.temp_c < 45.1);        // 1450 tenths less 100 degrees
    CHECK(r.battery_a < -0.9 && r.battery_a > -1.1);  // the document says positive is discharge: turned here so that charging is positive
    bool fault_bit = false;
    for (const Fault& f : r.faults) if (f.raw == "fault_bit_17") fault_bit = true;   // bit 1 of the word at 104
    CHECK(fault_bit && nothing_forbidden_was_sent(line, "modbus-table"));
    for (const Bytes& b : line.sent) CHECK(b.size() == 8 && b[1] == 0x03);
    // a unit that has not some of the registers is still read from the others
    regs.erase(186);
    regs.erase(500);
    Session partial;
    partial.arm(true);
    SimLine thin;
    thin.responder = sim::modbus(regs);
    partial.start(thin, config("modbus-table"), 0);
    run(partial);
    CHECK(partial.state() == State::kDone && partial.inverter().grid_v > 230 && !known(partial.inverter().pv_w));
    // what the map does not name is unknown, and a fault word that did not answer is not "no faults"
    CHECK(!known(r.out_hz) && !known(r.load_percent) && !known(r.bus_v) && !known(r.out_va) && r.faults_read);
    for (std::uint16_t word : {103, 104, 105, 106}) regs.erase(word);
    Session blind;
    blind.arm(true);
    SimLine without;
    without.responder = sim::modbus(regs);
    blind.start(without, config("modbus-table"), 0);
    run(blind);
    CHECK(blind.state() == State::kDone && !blind.inverter().faults_read);
    // nothing answers
    Session dead;
    dead.arm(true);
    SimLine mute;
    mute.silent = true;
    dead.start(mute, config("modbus-table"), 0);
    run(dead);
    CHECK(dead.state() == State::kFailed);
    // the address of the unit is the one of the configuration
    Session other;
    other.arm(true);
    SimLine addressed;
    SessionConfig c = config("modbus-table");
    c.address = 7;
    addressed.responder = sim::modbus(regs, 7);
    other.start(addressed, c, 0);
    run(other);
    CHECK(other.state() == State::kDone && addressed.sent[0][0] == 7);
  }
  {
    // Easun / SMG II
    std::map<std::uint16_t, std::uint16_t> regs;
    for (std::uint16_t r = 201; r <= 234; ++r) regs[r] = 0;
    regs[201] = 3; regs[202] = 2300; regs[203] = 5000; regs[210] = 2300; regs[212] = 5000; regs[213] = 640; regs[214] = 700; regs[215] = 512; regs[225] = 21; regs[229] = 80;
    regs[100] = 0; regs[101] = 0; regs[108] = 0; regs[109] = 0x0200;   // the warning "battery low"... bit 9 of the second word is bit 9 of the 32 bits: battery open
    Session s;
    s.arm(true);
    SimLine line;
    line.responder = sim::modbus(regs);
    s.start(line, config("modbus-smg2"), 0);
    run(s);
    CHECK(s.state() == State::kDone && s.inverter().out_v > 229 && s.inverter().load_percent == 21 && s.inverter().battery_v > 51 && s.inverter().faults_read);
    CHECK(nothing_forbidden_was_sent(line, "modbus-smg2"));
  }

  // ---- Victron VE.Direct: only listened to ----
  {
    const Bytes block = sim::vedirect_block({{"PID", "0xA389"}, {"V", "26201"}, {"I", "-1500"}, {"SOC", "932"}, {"T", "22"}});
    Session s;
    s.arm(true);
    SimLine line;
    line.stream = block;
    line.stream.insert(line.stream.end(), block.begin(), block.end());
    s.start(line, config("vedirect-monitor"), 0);
    run(s);
    CHECK(s.state() == State::kDone && s.batteries().size() == 1 && s.batteries()[0].pack_v > 26.1 && s.batteries()[0].pack_v < 26.3 && s.batteries()[0].soc_percent == 93 && line.sent.empty());
    CHECK(line.opened == Port::kTtl && line.baud == 19200);
  }

  // ---- the port is always closed, and nothing is sent on a second try ----
  {
    Session s;
    s.arm(true);
    SimLine line;
    line.responder = sim::daly(sim::good_pack());
    s.start(line, config("daly"), 0);
    run(s);
    const std::size_t first = line.sent.size();
    CHECK(s.start(line, config("daly"), 1000000));   // a second check on the same port
    run(s, 100000, 1000000);
    CHECK(s.state() == State::kDone && line.sent.size() == first * 2 && line.opens == 2);
  }

  FINISH("test_tester_session");
}
