// ARMOR-NODE-SOLAR-HMI host tests - the PI18 and PI17 dialects of the Voltronic inverters: the questions that may be built, the replies with their CRC, the framer, the general status, the
// mode, the faults and warnings, the PI17 power sheet and the fuzz of the readers with a fixed seed.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <cstdint>
#include <string>
#include <vector>

#include "../core/voltronic_pi18.hpp"
#include "check.hpp"

using namespace armor::solar::voltronic;

static bool near(double a, double b) { return a - b < 0.0005 && b - a < 0.0005; }

// A reply of PI18 as the inverter sends it: ^D, the length (payload + 3, three digits), the payload, the CRC and CR; or ^0 / ^1 and the CRC.
static std::vector<std::uint8_t> reply_of(char kind, const std::string& payload) {
  std::string head = std::string("^") + kind;
  if (kind == 'D') {
    const std::size_t length = payload.size() + 3;
    head += static_cast<char>('0' + (length / 100) % 10);
    head += static_cast<char>('0' + (length / 10) % 10);
    head += static_cast<char>('0' + length % 10);
    head += payload;
  }
  std::vector<std::uint8_t> out(head.begin(), head.end());
  const std::array<std::uint8_t, 2> crc = wire_crc(out.data(), out.size());
  out.push_back(crc[0]);
  out.push_back(crc[1]);
  out.push_back('\r');
  return out;
}

static std::string general_status() {
  return "2300,500,2300,500,0500,0480,010,480,480,000,000,020,080,035,030,030,0300,0200,1200,1000,0,2,1,1,1,1,1,0";
}

static void questions_and_replies() {
  std::vector<std::uint8_t> out;
  CHECK(pi18::allowed("GS") && pi18::allowed("PIRI") && pi18::allowed("FWS") && !pi18::allowed("PSDV") && !pi18::allowed("MCHGCR") && !pi18::allowed(""));
  CHECK(pi18::build_command("GS", out) && out.size() == 10 && out[0] == '^' && out[1] == 'P' && out[2] == '0' && out[3] == '0' && out[4] == '5' && out[5] == 'G' && out[6] == 'S' && out.back() == '\r');
  CHECK(pi18::build_command("MOD", out) && out[4] == '6');
  CHECK(!pi18::build_command("POP02", out) && out.empty());
  CHECK(!pi18::build_command("PSDV", out));

  pi18::Kind kind = pi18::Kind::kNak;
  std::string payload;
  std::vector<std::uint8_t> frame = reply_of('D', "02");
  CHECK(pi18::parse_reply(frame.data(), frame.size(), kind, payload) && kind == pi18::Kind::kData && payload == "02");
  frame = reply_of('1', "");
  CHECK(frame.size() == 5 && pi18::parse_reply(frame.data(), frame.size(), kind, payload) && kind == pi18::Kind::kAck && payload.empty());
  frame = reply_of('0', "");
  CHECK(pi18::parse_reply(frame.data(), frame.size(), kind, payload) && kind == pi18::Kind::kNak);
  // spoiled: too short, not a frame, wrong CRC, a refusal that is longer than it says, another letter, a length that is not digits or is not the real one
  CHECK(!pi18::parse_reply(frame.data(), 3, kind, payload));
  std::vector<std::uint8_t> bad = reply_of('D', "02");
  bad[0] = '(';
  CHECK(!pi18::parse_reply(bad.data(), bad.size(), kind, payload));
  bad = reply_of('D', "02");
  bad[bad.size() - 1] = 'x';
  CHECK(!pi18::parse_reply(bad.data(), bad.size(), kind, payload));
  bad = reply_of('D', "02");
  bad[5] ^= 0x01;   // a payload byte changed under its CRC
  CHECK(!pi18::parse_reply(bad.data(), bad.size(), kind, payload));
  bad = reply_of('1', "");
  bad.insert(bad.begin() + 2, 'x');
  CHECK(!pi18::parse_reply(bad.data(), bad.size(), kind, payload));
  CHECK(!pi18::parse_reply(reply_of('X', "").data(), 5, kind, payload));
  CHECK(!pi18::parse_reply(reply_of('D', "").data(), 5, kind, payload));
  std::vector<std::uint8_t> letters{'^', 'D', '0', 'x', '5', 'A', 'B'};
  const std::array<std::uint8_t, 2> crc = wire_crc(letters.data(), letters.size());
  letters.push_back(crc[0]); letters.push_back(crc[1]); letters.push_back('\r');
  CHECK(!pi18::parse_reply(letters.data(), letters.size(), kind, payload));
  bad = reply_of('D', "02");
  bad[4] = '9';   // the length it declares is not the one it has (the CRC is made again)
  const std::array<std::uint8_t, 2> again = wire_crc(bad.data(), bad.size() - 3);
  bad[bad.size() - 3] = again[0]; bad[bad.size() - 2] = again[1];
  CHECK(!pi18::parse_reply(bad.data(), bad.size(), kind, payload));
}

static void framer() {
  pi18::ReplyFramer framer;
  std::vector<std::uint8_t> frame;
  const std::vector<std::uint8_t> reply = reply_of('D', "05");
  // noise before the frame, a restart in the middle of a frame, the frame
  bool done = false;
  for (const char c : std::string("junk")) done = done || framer.feed(static_cast<std::uint8_t>(c), frame);
  CHECK(!done);
  for (const char c : std::string("^D00")) done = done || framer.feed(static_cast<std::uint8_t>(c), frame);
  CHECK(!done);
  for (const std::uint8_t b : reply) { const bool ready = framer.feed(b, frame); if (ready) done = true; }
  CHECK(done && frame == reply);
  // a frame that never ends is dropped at the limit, and the next one still comes
  framer.feed('^', frame);
  for (int i = 0; i < 400; ++i) CHECK(!framer.feed('A', frame));
  framer.clear();
  bool second = false;
  for (const std::uint8_t b : reply) second = framer.feed(b, frame) || second;
  CHECK(second && frame == reply);
  framer.feed('^', frame);
  framer.clear();
  CHECK(!framer.feed('x', frame));
}

static void general_status_and_mode() {
  Status s;
  CHECK(pi18::parse_gs(general_status(), s));
  CHECK(near(s.grid_v, 230.0) && near(s.grid_hz, 50.0) && near(s.out_v, 230.0) && near(s.out_hz, 50.0) && near(s.out_va, 500) && near(s.out_w, 480) && near(s.load_percent, 10));
  CHECK(near(s.battery_v, 48.0) && near(s.battery_v_scc, 48.0) && near(s.battery_discharge_a, 0) && near(s.battery_charge_a, 20) && near(s.battery_percent, 80) && near(s.heatsink_c, 35));
  CHECK(near(s.pv_w, 500) && s.has_pv_w && near(s.input_v[0], 120.0) && near(s.input_v[1], 100.0) && near(s.input_w[0], 300) && near(s.input_w[1], 200));
  CHECK(near(s.pv_v, 120.0) && near(s.pv_a, 500 / 120.0) && s.pv_a_calculated && s.load_on && s.scc_charging && s.charging && s.ac_charging && !s.config_changed && s.grid_flow == 1);
  // the second input works harder: it is the one shown
  std::string second = general_status();
  second.replace(second.find("0300,0200"), 9, "0100,0900");
  CHECK(pi18::parse_gs(second, s) && near(s.pv_v, 100.0));
  // the temperatures of a cold shed may be below zero, nothing else may; fewer than 27 fields, a word, and an extra field are not the status
  std::string cold = general_status();
  cold.replace(cold.find("035,030,030"), 11, "-05,-10,-02");
  CHECK(pi18::parse_gs(cold, s) && near(s.heatsink_c, -5));
  std::string negative = general_status();
  negative.replace(negative.find("2300"), 4, "-300");
  CHECK(!pi18::parse_gs(negative, s));
  CHECK(!pi18::parse_gs("1,2,3", s) && !pi18::parse_gs("", s));
  std::string word = general_status();
  word.replace(word.find("0500"), 4, "abcd");
  CHECK(!pi18::parse_gs(word, s));
  std::string short_list = general_status();
  short_list.erase(short_list.rfind(",1,0"));   // 26 fields
  CHECK(!pi18::parse_gs(short_list, s));
  // an older unit sends 27 fields; the line direction is a word the document does not have
  std::string old_unit = general_status();
  old_unit.erase(old_unit.rfind(",0"));
  CHECK(pi18::parse_gs(old_unit, s) && s.grid_flow == 1);
  std::string odd_flow = general_status();
  odd_flow.replace(odd_flow.rfind(",1,0"), 4, ",7,0");
  Status flow;
  CHECK(pi18::parse_gs(odd_flow, flow) && flow.grid_flow == -1);
  // an absurd load is held at its limit and the reading still goes out
  std::string absurd = general_status();
  absurd.replace(absurd.find(",010,"), 5, ",999,");
  CHECK(pi18::parse_gs(absurd, s) && near(s.load_percent, 200) && !s.clamped.empty());
  // no panel power: no current
  std::string dark = general_status();
  dark.replace(dark.find("0300,0200,1200,1000"), 19, "0000,0000,0000,0000");
  CHECK(pi18::parse_gs(dark, s) && near(s.pv_a, 0) && near(s.pv_w, 0));

  char mode = 0;
  const char* letters = "PSLBFL";
  for (char digit = '0'; digit <= '5'; ++digit) {
    const std::string number = std::string("0") + digit;
    CHECK(pi18::parse_mod(number, mode) && mode == letters[digit - '0']);
  }
  CHECK(!pi18::parse_mod("06", mode) && !pi18::parse_mod("5", mode) && !pi18::parse_mod("10", mode) && !pi18::parse_mod("0x", mode) && !pi18::parse_mod("", mode));
  CHECK(std::string(pi18::reported_mod("02")) == "bypass" && std::string(pi18::reported_mod("05")) == "hybrid" && pi18::reported_mod("03") == nullptr);
}

static void faults_and_warnings() {
  std::vector<std::string> active;
  CHECK(pi18::parse_fws("0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0", active) && active.empty());
  CHECK(pi18::parse_fws("5,1,0,1,0,0,0,0,1,0,0,0,0,0,0,0,1,7", active));
  CHECK(active.size() == 6 && active[0] == "inverter_fault" && active[1] == "fault_code_5" && active[2] == "line_fail" && active[3] == "over_temperature" && active[4] == "overload" && active[5] == "battery_too_low_to_charge_scc2");
  CHECK(!pi18::parse_fws("0,0,0", active) && active.empty());
  CHECK(!pi18::parse_fws("0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,x", active));
  CHECK(!pi18::parse_fws("0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,-1", active));
}

static const char* const kPi17Gs = "3000,0,100,0,520,80,50,2300,2300,2300,5000,10,0,0,2300,2300,2300,5000,20,0,0,35,40,0";
static const char* const kPi17Ps = "1500,500,800,100,100,100,300,200,200,200,600,210,210,210,630,40,1,1,1,1,1,2";

static void pi17_dialect() {
  std::vector<std::uint8_t> out;
  CHECK(pi17::build_command("GS", out) && std::string(out.begin(), out.end()) == "^P003GS\r");
  CHECK(pi17::build_command("MOD", out) && std::string(out.begin(), out.end()) == "^P004MOD\r");
  CHECK(pi17::build_command("PS", out) && pi17::build_command("WS", out) && pi17::build_command("ID", out));
  CHECK(!pi17::build_command("PSDV", out) && out.empty() && !pi17::build_command("FWS", out));

  std::vector<double> v;
  CHECK(pi17::numbers("1,,3", v) && v.size() == 3 && near(v[1], 0) && near(v[2], 3));
  CHECK(!pi17::numbers("1,x", v));
  CHECK(!pi17::numbers(std::string(60, ',') + "1", v));

  Status s;
  CHECK(pi17::parse_gs(kPi17Gs, s));
  CHECK(near(s.battery_v, 52.0) && near(s.battery_percent, 80) && near(s.battery_charge_a, 5.0) && near(s.battery_discharge_a, 0) && near(s.grid_v, 230.0) && near(s.grid_hz, 50.0));
  CHECK(near(s.out_v, 230.0) && near(s.out_hz, 50.0) && near(s.heatsink_c, 40) && near(s.pv_v, 300.0) && near(s.input_v[0], 300.0) && near(s.input_a[0], 10.0) && near(s.input_a[1], 0));
  CHECK(near(s.grid_a, 1.0) && near(s.out_a, 2.0) && near(s.pv_a, 10.0) && !s.pv_a_calculated);
  // discharging, and the second input that works harder with its own current
  Status second;
  CHECK(pi17::parse_gs("1000,3000,50,150,520,80,-70,2300,2300,2300,5000,,,,2300,2300,2300,5000,,,,35", second));
  CHECK(near(second.battery_discharge_a, 7.0) && near(second.battery_charge_a, 0) && near(second.pv_v, 300.0) && near(second.pv_a, 15.0) && !second.pv_a_calculated && near(second.heatsink_c, 35));
  CHECK(near(second.grid_a, -1) && near(second.out_a, -1));
  // no panel currents: the current is worked out later
  Status calculated;
  CHECK(pi17::parse_gs("3000,0,,,520,80,50,2300,2300,2300,5000,,,,2300,2300,2300,5000,,,,35", calculated));
  CHECK(calculated.pv_a_calculated && near(calculated.input_a[0], -1));
  CHECK(!pi17::parse_gs("3000,0,100", s) && !pi17::parse_gs("3000,0,100,0,,80,50,2300,2300,2300,5000,10,0,0,2300,2300,2300,5000,20,0,0,35", s));
  CHECK(!pi17::parse_gs("3000,0,100,0,5200,,50,2300,2300,2300,5000,10,0,0,2300,2300,2300,5000,20,0,0,35", s));

  // PS completes what GS filled
  Status p = s;
  CHECK(pi17::parse_ps(kPi17Ps, p));
  CHECK(near(p.pv_w, 2000) && p.has_pv_w && near(p.input_w[0], 1500) && near(p.input_w[1], 500) && p.has_grid_w && near(p.grid_w, -300) && p.has_battery_w && near(p.battery_w, 800));
  CHECK(near(p.out_w, 600) && near(p.out_va, 630) && near(p.load_percent, 40) && p.load_on && p.charging && p.ac_charging && p.scc_charging);
  // taking from the grid, discharging the battery, the totals not said
  Status q;
  CHECK(pi17::parse_ps("0,0,800,100,,,,200,,,,210,,,,40,0,0,0,2,0,1", q));
  CHECK(q.has_grid_w && near(q.grid_w, 100) && near(q.battery_w, -800) && near(q.out_w, 200) && near(q.out_va, 210) && !q.load_on && !q.charging && !q.ac_charging && !q.scc_charging);
  Status quiet;
  CHECK(pi17::parse_ps(",,,,,,,,,,,,,,,,,,,,,", quiet) && !quiet.has_grid_w && !quiet.has_battery_w);
  CHECK(!pi17::parse_ps("1,2,3", quiet) && !pi17::parse_ps("a,b,c,d,e,f,g,h,i,j,k,l,m,n,o,p,q,r,s,t,u,v", quiet));

  char mode = 0;
  const char* letters = "PSLBFLL";
  for (char digit = '0'; digit <= '6'; ++digit) CHECK(pi17::parse_mod(std::string("0") + digit, mode) && mode == letters[digit - '0']);
  CHECK(!pi17::parse_mod("07", mode) && !pi17::parse_mod("0", mode) && !pi17::parse_mod("1x", mode));
  CHECK(std::string(pi17::reported_mod("02")) == "bypass" && std::string(pi17::reported_mod("05")) == "hybrid" && std::string(pi17::reported_mod("06")) == "charging" && pi17::reported_mod("00") == nullptr);

  std::vector<std::string> active;
  CHECK(pi17::parse_ws("0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0", active) && active.empty());
  CHECK(pi17::parse_ws("1,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,1", active) && active.size() == 4 && active[0] == "pv1_loss" && active[1] == "battery_low" && active[2] == "overload" && active[3] == "grid_wave_loss");
  CHECK(!pi17::parse_ws("0,0,0", active) && active.empty());
}

// Random text of digits, commas and minus signs: no reader stops, and what is read stays in the limits of the message.
static void fuzz_with_a_fixed_seed() {
  std::uint32_t state = 0xC2B2AE35u;
  const auto next = [&state]() {
    state ^= state << 13; state ^= state >> 17; state ^= state << 5;
    return state;
  };
  static const char kAlphabet[] = "0123456789,,,,,-x.";
  int read_gs = 0, read_ps = 0;
  for (int round = 0; round < 20000; ++round) {
    std::string text;
    const std::size_t fields = 15 + next() % 20;
    for (std::size_t f = 0; f < fields; ++f) {
      if (f > 0) text += ',';
      const std::size_t digits = next() % 5;
      for (std::size_t d = 0; d < digits; ++d) text += kAlphabet[next() % (sizeof kAlphabet - 1)];
    }
    Status s;
    if (pi18::parse_gs(text, s) || pi17::parse_gs(text, s)) { ++read_gs; CHECK(s.load_percent >= 0 && s.load_percent <= 200 && s.battery_v >= 0 && s.battery_v <= 1000); }
    if (pi17::parse_ps(text, s)) { ++read_ps; CHECK(s.out_w >= 0 && s.out_w <= 100000); }
    std::vector<std::string> list;
    pi18::parse_fws(text, list);
    pi17::parse_ws(text, list);
    char mode = 0;
    pi18::parse_mod(text.substr(0, 2), mode);
    std::vector<std::uint8_t> frame(text.begin(), text.end());
    pi18::Kind kind = pi18::Kind::kData;
    std::string payload;
    pi18::parse_reply(frame.data(), frame.size(), kind, payload);
  }
  CHECK(read_gs > 0 && read_ps > 0 && read_gs < 2000);   // the limits above were exercised, and nearly all of the made-up text is refused   // made-up text is never taken for a reading
  // well made lists with random numbers are always read
  for (int round = 0; round < 500; ++round) {
    std::string text;
    for (int f = 0; f < 28; ++f) text += (f > 0 ? "," : "") + std::to_string(next() % 100000);
    Status s;
    CHECK(pi18::parse_gs(text, s));
    CHECK(s.load_percent <= 200 && s.pv_v <= 1500 && s.battery_percent <= 100);
  }
}

int main() {
  questions_and_replies();
  framer();
  general_status_and_mode();
  faults_and_warnings();
  pi17_dialect();
  fuzz_with_a_fixed_seed();
  // the serial number that some units mask with asterisks, and the model name of QMN
  std::string serial, model;
  CHECK(parse_qid("**********0024", serial) && serial == "**********0024" && parse_qid("92931701100510", serial) && serial == "92931701100510");
  CHECK(!parse_qid("**************", serial) && !parse_qid("*******", serial) && !parse_qid("*****-0024", serial) && serial == "92931701100510");
  CHECK(parse_qmn("VMIII-3000", model) && model == "VMIII-3000" && parse_qmn("MAX_6.2-kW", model) && model == "MAX_6.2-kW");
  CHECK(!parse_qmn("", model) && !parse_qmn("NAK", model) && !parse_qmn(std::string(25, 'x'), model) && !parse_qmn("VM III", model) && model == "MAX_6.2-kW");
  // the date of QT: only a day that exists is taken (the last day of each month, leap years, February that has no 30th)
  std::string day;
  CHECK(parse_qt("20261128122606", day) && day == "20261128");
  CHECK(parse_qt("20240229000000", day) && day == "20240229" && parse_qt("20000229000000", day) && day == "20000229");
  CHECK(parse_qt("20261231235959", day) && day == "20261231" && parse_qt("20260430000000", day) && day == "20260430");
  CHECK(!parse_qt("20260231000000", day) && !parse_qt("20260229000000", day) && !parse_qt("20240230000000", day) && !parse_qt("20260431000000", day));
  CHECK(!parse_qt("20260631000000", day) && !parse_qt("20260931000000", day) && !parse_qt("20261131000000", day) && !parse_qt("20261232000000", day));
  CHECK(!parse_qt("20260100000000", day) && !parse_qt("20260001000000", day) && !parse_qt("20261301000000", day) && !parse_qt("19991231000000", day));
  CHECK(!parse_qt("2026112812260", day) && !parse_qt("2026112812260x", day) && day == "20260430");
  FINISH("test_voltronic_pi18");
}
