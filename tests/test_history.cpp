// ARMOR-NODE-SOLAR-HMI host tests - the history of a stack as the screen reads it from the server: the shape of GET /api/v1/panel/solar/history, the figures Studio derives from it, the
// cuts and answers that cannot be read, and the path and the reading of the link.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "history_data.hpp"
#include "plant.hpp"
#include "server_link.hpp"

using namespace armor::solarhmi;

namespace {

// An answer as ARMOR-SERVER gives it: what the store records of each sample (t, modules, soc_percent, voltage_v, current_a, temperature_max_c, cell_min_v, cell_max_v, energy_kwh).
const char* const kServerAnswer =
    R"({"node_id":"solar-1","device":"stack-1","kind":"battery","minutes":180,"samples":[)"
    R"({"t":1799999400000,"modules":4,"soc_percent":61,"voltage_v":52.4,"current_a":10.5,"temperature_max_c":24.1,"cell_min_v":3.488,"cell_max_v":3.501,"energy_kwh":4.52},)"
    R"({"t":1799999700000,"modules":4,"soc_percent":62,"voltage_v":52.5,"current_a":-12,"temperature_max_c":24.3,"cell_min_v":3.49,"cell_max_v":3.52,"energy_kwh":4.55},)"
    R"({"t":1800000000000,"modules":4,"soc_percent":63,"voltage_v":52.6,"current_a":0,"temperature_max_c":24.4,"cell_min_v":3.5,"cell_max_v":3.5,"energy_kwh":4.6}]})";

struct FakeServer {
  std::map<std::string, HttpAnswer> answers;
  std::vector<std::string> asked;
  Transport transport() {
    return [this](const std::string& path) {
      asked.push_back(path);
      const auto found = answers.find(path);
      return found == answers.end() ? HttpAnswer{404, ""} : found->second;
    };
  }
};

double at(const HistoryPoint& point, Metric metric) { return *value_of(point, metric); }
bool same(double a, double b) { return std::fabs(a - b) < 1e-9; }

}  // namespace

int main() {
  {   // an inverter: its panels, load, grid and the battery side
    History inverter;
    CHECK(read_history("{\"node_id\":\"n\",\"device\":\"i\",\"kind\":\"inverter\",\"minutes\":60,\"samples\":[{\"t\":1000,\"pv_w\":900,\"out_w\":120,\"grid_v\":231,\"battery_v\":53.2,\"battery_a\":-4,\"battery_percent\":80}]}", inverter) == HistoryError::kNone);
    CHECK(inverter.points.size() == 1 && value_of(inverter.points[0], Metric::kPv) && *value_of(inverter.points[0], Metric::kPv) == 900);
    CHECK(value_of(inverter.points[0], Metric::kLoad) && value_of(inverter.points[0], Metric::kGrid) && value_of(inverter.points[0], Metric::kSoc) && !value_of(inverter.points[0], Metric::kCellMax));
  }
  // ---- the answer of the server, as it is ----
  History history;
  CHECK(read_history(kServerAnswer, history) == HistoryError::kNone);
  CHECK(history.node == "solar-1" && history.device == "stack-1" && history.minutes == 180);
  CHECK(history.points.size() == 3 && history.skipped == 0);
  CHECK(history.points[0].t_ms == 1799999400000LL && history.points[2].t_ms == 1800000000000LL);
  CHECK(same(at(history.points[0], Metric::kVoltage), 52.4) && same(at(history.points[0], Metric::kCurrent), 10.5));
  CHECK(same(at(history.points[0], Metric::kSoc), 61) && same(at(history.points[0], Metric::kTemperature), 24.1));
  CHECK(same(at(history.points[0], Metric::kCellMax), 3.501) && same(at(history.points[0], Metric::kCellMin), 3.488));
  // what Studio derives: the power is voltage times current (negative when the battery gives), the spread of the cells in millivolts
  CHECK(std::fabs(at(history.points[0], Metric::kPower) - 52.4 * 10.5) < 1e-9);
  CHECK(std::fabs(at(history.points[1], Metric::kPower) - 52.5 * -12.0) < 1e-9 && at(history.points[1], Metric::kPower) < 0);
  CHECK(same(at(history.points[0], Metric::kSpread), 13) && same(at(history.points[1], Metric::kSpread), 30) && same(at(history.points[2], Metric::kSpread), 0));
  CHECK(!history.empty());

  // ---- a value that is missing is not there, and the figures that follow from it are not there either ----
  History partial;
  CHECK(read_history(R"({"node_id":"n","device":"d","minutes":60,"samples":[{"t":1000,"soc_percent":50},{"t":2000,"voltage_v":50,"current_a":2},{"t":3000,"cell_min_v":3.3,"cell_max_v":3.31}]})", partial) ==
        HistoryError::kNone);
  CHECK(partial.points.size() == 3);
  CHECK(!value_of(partial.points[0], Metric::kVoltage) && !value_of(partial.points[0], Metric::kPower) && value_of(partial.points[0], Metric::kSoc));
  CHECK(value_of(partial.points[1], Metric::kPower) && same(*value_of(partial.points[1], Metric::kPower), 100.0) && !value_of(partial.points[1], Metric::kSoc));
  CHECK(!value_of(partial.points[1], Metric::kSpread) && value_of(partial.points[2], Metric::kSpread) && same(*value_of(partial.points[2], Metric::kSpread), 10.0));

  // ---- an inverter with two panel inputs: each one apart, pv_w stays their sum; with one input there is neither ----
  History panels;
  CHECK(read_history(R"({"node_id":"n","device":"d","kind":"inverter","samples":[{"t":1,"pv_w":900,"pv2_w":300},{"t":2,"pv_w":900}]})", panels) == HistoryError::kNone);
  CHECK(same(*value_of(panels.points[0], Metric::kPv1), 600.0) && same(*value_of(panels.points[0], Metric::kPv2), 300.0) && same(*value_of(panels.points[0], Metric::kPv), 900.0));
  CHECK(!value_of(panels.points[1], Metric::kPv1) && !value_of(panels.points[1], Metric::kPv2));

  // ---- figures out of the range of the contract are left out, never drawn as a zero ----
  History odd;
  CHECK(read_history(R"({"node_id":"n","device":"d","minutes":60,"samples":[{"t":1000,"voltage_v":5000,"soc_percent":150,"current_a":"high","temperature_max_c":300,"cell_min_v":-1,"cell_max_v":11}]})", odd) ==
        HistoryError::kNone);
  CHECK(odd.points.size() == 1);
  for (std::size_t m = 0; m < kMetricCount; ++m) CHECK(!odd.points[0].v[m]);
  // an inverted spread (the lowest above the highest) is not a spread
  History inverted;
  CHECK(read_history(R"({"node_id":"n","device":"d","samples":[{"t":1,"cell_min_v":3.4,"cell_max_v":3.3}]})", inverted) == HistoryError::kNone);
  CHECK(!value_of(inverted.points[0], Metric::kSpread));

  // ---- a sample without a time, or going back in time, is skipped and counted ----
  History order;
  CHECK(read_history(R"({"node_id":"n","device":"d","samples":[{"t":3000,"soc_percent":1},{"t":2000,"soc_percent":2},{"soc_percent":3},{"t":"x","soc_percent":4},5,{"t":4000,"soc_percent":6}]})", order) ==
        HistoryError::kNone);
  CHECK(order.points.size() == 2 && order.skipped == 4);
  CHECK(order.points[0].t_ms == 3000 && order.points[1].t_ms == 4000);

  // ---- an answer that cannot be read leaves nothing ----
  History bad;
  CHECK(read_history("{not json", bad) == HistoryError::kNotJson && bad.empty());
  CHECK(read_history(R"({"node_id":"n","device":"d"})", bad) == HistoryError::kShape && bad.empty());
  CHECK(read_history(R"({"samples":{}})", bad) == HistoryError::kShape);
  CHECK(read_history("[]", bad) == HistoryError::kShape);
  CHECK(read_history(std::string(armor::json::kMaxText + 1, ' '), bad) == HistoryError::kTooBig && bad.empty());
  // an empty history is a history with nothing in it, not an error
  CHECK(read_history(R"({"node_id":"n","device":"d","minutes":60,"samples":[]})", bad) == HistoryError::kNone && bad.empty());

  // ---- more samples than the limit: the oldest go ----
  {
    std::string many = R"({"node_id":"n","device":"d","samples":[)";
    const std::size_t count = kMaxHistoryPoints + 10;
    for (std::size_t i = 0; i < count; ++i) many += std::string(i == 0 ? "" : ",") + R"({"t":)" + std::to_string(1000 + i) + R"(,"soc_percent":50})";
    many += "]}";
    History big;
    CHECK(read_history(many, big) == HistoryError::kNone);
    CHECK(big.points.size() == kMaxHistoryPoints && big.skipped == 10);
    CHECK(big.points.back().t_ms == static_cast<std::int64_t>(1000 + count - 1) && big.points.front().t_ms == 1010);
  }

  // ---- the made-up installation answers the way the server does ----
  for (const sim::Scenario scenario : {sim::Scenario::kNormal, sim::Scenario::kLowCharge, sim::Scenario::kNodeSilent}) {
    History made;
    CHECK(read_history(sim::history_answer(scenario, 360), made) == HistoryError::kNone);
    CHECK(made.node == "solar-sim" && made.device == "stack-1" && made.minutes == 360 && made.skipped == 0);
    CHECK(made.points.size() >= 38 && made.points.size() <= 96);
    CHECK(made.points.back().t_ms == sim::kHistoryEndMs);
    for (std::size_t i = 1; i < made.points.size(); ++i) CHECK(made.points[i].t_ms > made.points[i - 1].t_ms);
    for (const HistoryPoint& point : made.points) CHECK(value_of(point, Metric::kPower) && value_of(point, Metric::kSpread));
  }
  History silent;
  CHECK(read_history(sim::history_answer(sim::Scenario::kNodeSilent, 360), silent) == HistoryError::kNone);
  CHECK(silent.points.size() < 96);   // the stretch the node was off is missing from the answer

  // ---- the path of the link ----
  CHECK(history_path("solar-1", "stack-1", 60) == "/api/v1/panel/solar/history?node=solar-1&device=stack-1&minutes=60");
  CHECK(history_path("solar-1", "stack-1", 0) == "/api/v1/panel/solar/history?node=solar-1&device=stack-1&minutes=1");
  CHECK(history_path("solar-1", "stack-1", 99999) == "/api/v1/panel/solar/history?node=solar-1&device=stack-1&minutes=43200");
  CHECK(history_path("solar-1", "stack-1", 10080) == "/api/v1/panel/solar/history?node=solar-1&device=stack-1&minutes=10080");
  CHECK(history_path("", "stack-1", 60).empty() && history_path("solar-1", "", 60).empty());
  CHECK(history_path("Solar-1", "stack-1", 60).empty());                       // capitals are not in the contract
  CHECK(history_path("solar 1", "stack-1", 60).empty());
  CHECK(history_path("solar-1", "stack/1", 60).empty() && history_path("solar-1", "a?b=c", 60).empty());   // nothing that changes the query
  CHECK(history_path("-solar", "stack-1", 60).empty() && history_path("solar-1", "_stack", 60).empty());   // a letter or a digit first, as the server asks
  CHECK(history_path("solar-1", std::string(33, 'a'), 60).empty() && !history_path("solar-1", std::string(32, 'a'), 60).empty());

  // ---- the reading of the link ----
  FakeServer server;
  const std::string path = history_path("solar-1", "stack-1", 180);
  server.answers[path] = {200, kServerAnswer};
  History got;
  CHECK(fetch_history(server.transport(), "solar-1", "stack-1", 180, got) == LinkResult::kOk);
  CHECK(got.points.size() == 3 && got.minutes == 180 && server.asked.size() == 1 && server.asked[0] == path);
  // an answer about another device is not taken for this one
  server.answers[path] = {200, R"({"node_id":"solar-2","device":"stack-1","minutes":180,"samples":[{"t":1,"soc_percent":5}]})"};
  CHECK(fetch_history(server.transport(), "solar-1", "stack-1", 180, got) == LinkResult::kBadAnswer && got.empty());
  server.answers[path] = {0, ""};
  CHECK(fetch_history(server.transport(), "solar-1", "stack-1", 180, got) == LinkResult::kNoServer);
  server.answers[path] = {401, ""};
  CHECK(fetch_history(server.transport(), "solar-1", "stack-1", 180, got) == LinkResult::kSignIn);
  server.answers[path] = {403, ""};
  CHECK(fetch_history(server.transport(), "solar-1", "stack-1", 180, got) == LinkResult::kNotAllowed);
  server.answers[path] = {404, ""};
  CHECK(fetch_history(server.transport(), "solar-1", "stack-1", 180, got) == LinkResult::kRefused);
  server.answers[path] = {200, "{not json"};
  CHECK(fetch_history(server.transport(), "solar-1", "stack-1", 180, got) == LinkResult::kBadAnswer && got.empty());
  // a name that cannot be asked is not asked
  server.asked.clear();
  CHECK(fetch_history(server.transport(), "Solar 1", "stack-1", 180, got) == LinkResult::kRefused && server.asked.empty());
  // the range is clamped to what the server gives a screen, and says what was really asked
  server.answers[history_path("solar-1", "stack-1", 43200)] = {200, kServerAnswer};
  CHECK(fetch_history(server.transport(), "solar-1", "stack-1", 100000, got) == LinkResult::kOk && got.minutes == 43200);

  FINISH("test_history");
}
