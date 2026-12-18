// ARMOR-NODE-SOLAR-HMI host tests: the options of the screen that are off by default - the spoken order on its way, silencing a battery notice, the charts of the whole bank and the
// installation page - with no screen, microphone or server: the answers are fed in as text.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include <cmath>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "demo_plant.hpp"
#include "notice_silence.hpp"
#include "panel_config.hpp"
#include "panel_console.hpp"
#include "panel_session.hpp"
#include "server_link.hpp"
#include "voice_link.hpp"

using namespace armor::solarhmi;

namespace {

void options_are_off() {
  PanelConfig config;
  CHECK(!config.voice_orders && !config.sound_repeat && !config.view_bank && !config.view_topology && !config.alert_silence);
  const PanelConfig empty = read_config("{}");
  CHECK(!empty.voice_orders && !empty.sound_repeat && !empty.view_bank && !empty.view_topology && !empty.alert_silence);
  for (const char* key : {"voice.orders", "sound.repeat", "view.bank", "view.topology", "alerts.silence"}) {
    CHECK(screen_value(config, key) == "off");
    CHECK(screen_set(config, key, "on") && screen_value(config, key) == "on");
    CHECK(!screen_set(config, key, "maybe") && screen_value(config, key) == "on");
  }
  const PanelConfig read = read_config(config_json(config));
  CHECK(read.voice_orders && read.sound_repeat && read.view_bank && read.view_topology && read.alert_silence);
}

void spoken_order() {
  CHECK(voice::base64("") == "" && voice::base64("a") == "YQ==" && voice::base64("ab") == "YWI=" && voice::base64("abc") == "YWJj");
  std::ifstream file(VOICE_CONFIG, std::ios::binary);
  std::ostringstream text;
  text << file.rdbuf();
  voice::Config config;
  CHECK(voice::read_config(text.str(), config) == voice::ConfigError::kNone);
  for (const char* language : voice::kLanguages) {
    const std::string header = voice::grammar_header(config, language);
    CHECK(!header.empty() && header.size() <= 8192);   // the longest the server takes
  }
  CHECK(voice::grammar_header(config, "xx").empty());
  std::string heard;
  CHECK(voice::answer_of(200, "{\"heard\":\"summary\"}", heard) == voice::Stage::kDone && heard == "summary");
  CHECK(voice::answer_of(403, "{\"code\":\"panel_voice_disabled\"}", heard) == voice::Stage::kOff && heard.empty());
  CHECK(voice::answer_of(404, "", heard) == voice::Stage::kOff);
  CHECK(voice::answer_of(0, "", heard) == voice::Stage::kFailed);
  CHECK(voice::answer_of(200, "nonsense", heard) == voice::Stage::kFailed);
  CHECK(voice::answer_of(200, "{\"heard\":3}", heard) == voice::Stage::kFailed);
  CHECK(std::string(voice::status_key(voice::Stage::kRecording)) == "voice_listening" && std::string(voice::status_key(voice::Stage::kDone)).empty());
}

void silencing() {
  CHECK(silence::id_of("node-1/bank", 0) == "node-1/bank" && silence::id_of("node-1/bank", 3) == "node-1/bank/3");
  CHECK(silence::id_of("node-1", 0).empty() && silence::id_of("a/b/c", 0).empty() && silence::id_of("A/b", 0).empty() && silence::id_of("a/b", 33).empty());
  CHECK(silence::pin_ok("1234") && silence::pin_ok("1234567890") && !silence::pin_ok("123") && !silence::pin_ok("12345678901") && !silence::pin_ok("12a4"));
  silence::Queue queue;
  CHECK(!queue.start("n/d", true, "1234", false));   // the switch of the screen is off
  CHECK(!queue.start("n/d", true, "12", true) && !queue.start("", true, "1234", true));
  CHECK(queue.take(true).body.empty());
  CHECK(queue.start("n/d", true, "1234", true) && queue.busy() && !queue.start("n/d", true, "1234", true));
  const silence::Job job = queue.take(true);
  CHECK(job.body == "{\"id\":\"n/d\",\"silenced\":true,\"pin\":\"1234\"}");
  CHECK(queue.take(true).body.empty());   // once
  queue.answered(HttpAnswer{403, "{\"code\":\"wrong_pin\"}"});
  CHECK(std::string(silence::status_key(queue.view())) == "silence_wrong_pin");
  queue.dismiss();
  CHECK(std::string(silence::status_key(queue.view())).empty());
  CHECK(queue.start("n/d", false, "1234", true));
  CHECK(queue.take(false).body.empty() && !queue.busy());   // switched off before it left
  CHECK(queue.start("n/d", false, "1234", true));
  queue.take(true);
  queue.answered(HttpAnswer{200, "{}"});
  CHECK(std::string(silence::status_key(queue.view())) == "silence_undone");
  const std::pair<const char*, const char*> codes[] = {{"pin_locked", "silence_locked"}, {"pin_not_set", "silence_no_pin"}, {"panel_local_only", "silence_server_off"}, {"other", "silence_failed"}};
  for (const auto& code : codes) {
    CHECK(queue.start("n/d", true, "1234", true));
    queue.take(true);
    queue.answered(HttpAnswer{403, std::string("{\"code\":\"") + code.first + "\"}"});
    CHECK(std::string(silence::status_key(queue.view())) == code.second);
  }
  CHECK(queue.start("n/d", true, "1234", true));
  queue.take(true);
  queue.answered(HttpAnswer{404, ""});   // a server without the route
  CHECK(std::string(silence::status_key(queue.view())) == "silence_server_off");
}

History stack_of(std::initializer_list<std::pair<std::int64_t, double>> currents) {
  History out;
  for (const auto& entry : currents) {
    HistoryPoint point;
    point.t_ms = entry.first;
    point.v[static_cast<std::size_t>(Metric::kCurrent)] = entry.second;
    point.v[static_cast<std::size_t>(Metric::kSoc)] = entry.second * 10;
    point.v[static_cast<std::size_t>(Metric::kCellMin)] = 3.2;
    point.v[static_cast<std::size_t>(Metric::kCellMax)] = 3.2 + entry.second / 1000.0;
    out.points.push_back(point);
  }
  return out;
}

void bank() {
  CHECK(bank_bucket_ms(60) == 60000 && bank_bucket_ms(1440) == 144000);
  const History merged = merge_bank({stack_of({{0, 1}, {60000, 2}}), stack_of({{1000, 5}}), History{}}, 60);
  CHECK(merged.device == std::string(kBankDevice) && merged.node.empty() && merged.minutes == 60);
  CHECK(merged.points.size() == 1);   // the second minute lacks a stack
  const HistoryPoint& point = merged.points[0];
  CHECK(std::fabs(*value_of(point, Metric::kCurrent) - 6) < 1e-9);
  CHECK(std::fabs(*value_of(point, Metric::kSoc) - 30) < 1e-9);
  CHECK(std::fabs(*value_of(point, Metric::kCellMax) - 3.205) < 1e-9);
  CHECK(std::fabs(*value_of(point, Metric::kSpread) - 5) < 1e-9);
  CHECK(!value_of(point, Metric::kPower));
  CHECK(merge_bank({}, 60).points.empty());

  History out;
  int asked = 0;
  const Transport silent = [&asked](const std::string&) {
    ++asked;
    return HttpAnswer{0, ""};
  };
  CHECK(fetch_bank(silent, {}, 60, out) == LinkResult::kRefused && asked == 0);
  CHECK(fetch_bank(silent, {{"demo", "battery-1"}, {"demo", "battery-2"}}, 60, out) == LinkResult::kNoServer && asked == 1);
  const Transport made = [](const std::string& path) {
    const std::string device = path.find("battery-2") != std::string::npos ? "battery-2" : "battery-1";
    return HttpAnswer{200, demo::history_answer(device, 60, 1900000000000LL)};
  };
  CHECK(fetch_bank(made, {{"demo", "battery-1"}, {"demo", "battery-2"}}, 60, out) == LinkResult::kOk && !out.points.empty());
}

void installation() {
  Topology topology;
  CHECK(read_topology(demo::topology_answer(), topology) == TopologyError::kNone);
  CHECK(topology.since == "2030-06-01 10:00");
  CHECK(topology.inverters.size() == 2 && topology.inverters[0].members.size() == 2 && topology.inverters[0].members[0] == "Inverter 1 \xC2\xB7 demo/inverter-1");
  CHECK(topology.groups.size() == 1 && topology.groups[0].works_with.size() == 2 && topology.groups[0].works_with[0] == "DEMO A");
  CHECK(topology.loose.size() == 1 && topology.loose[0].battery);
  CHECK(topology.warnings.size() == 1 && topology.warnings[0].code == "unassigned");
  CHECK(read_topology("x", topology) == TopologyError::kNotJson && topology.inverters.empty());
  CHECK(read_topology("{}", topology) == TopologyError::kShape);
  const Transport refused = [](const std::string&) { return HttpAnswer{403, ""}; };
  CHECK(fetch_topology(refused, topology) == LinkResult::kNotAllowed);
  const Transport answered = [](const std::string& path) { return HttpAnswer{path == kEnergyTopologyPath ? 200 : 404, demo::topology_answer()}; };
  CHECK(fetch_topology(answered, topology) == LinkResult::kOk && topology.groups.size() == 1);
}

void session_for_a_recording() {
  int sign_ins = 0;
  PanelSession session(
      [&sign_ins](bool, const std::string&, const std::string&, const std::string&) {
        ++sign_ins;
        return RawAnswer{200, "", "s=1"};
      },
      "panel", "secret");
  CHECK(session.ensure(0) && session.ensure(1) && sign_ins == 1 && session.cookie() == "s=1");
  session.forget();
  CHECK(!session.signed_in() && session.ensure(2) && sign_ins == 2);
}

}  // namespace

int main() {
  options_are_off();
  spoken_order();
  silencing();
  bank();
  installation();
  session_for_a_recording();
  FINISH("test_screen_extras");
}
