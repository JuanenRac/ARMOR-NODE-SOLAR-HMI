// ARMOR-NODE-SOLAR-HMI host tests - the energy page: the answer of GET /api/v1/energy/history for the inverters as the screen reads it, the periods and totals that are missing or
// cannot be read, the path and the reading of the link, and the arithmetic of the bars.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "demo_plant.hpp"
#include "energy_data.hpp"
#include "screen_model.hpp"
#include "server_link.hpp"

using namespace armor::solarhmi;

namespace {

const char* const kAnswer =
    R"({"kind":"inverter","subject":"total","step":"6h","coverage_pct":90,"partial":true,)"
    R"("totals":{"pv_wh":30000,"load_wh":20000,"battery_charge_wh":5000,"battery_discharge_wh":4000,"grid_import_est_wh":3500,"pv_counter_wh":1},)"
    R"("buckets":[)"
    R"({"start":"a","end":"b","coverage_pct":100,"sources":1,"sources_expected":1,"partial":false,"values":{"pv_wh":1000,"load_wh":2000,"battery_charge_wh":0,"battery_discharge_wh":500,"grid_import_est_wh":null}},)"
    R"({"start":"b","end":"c","coverage_pct":55.4,"sources":1,"sources_expected":1,"partial":true,"values":{"pv_wh":4000,"load_wh":1500,"battery_charge_wh":2000,"battery_discharge_wh":0,"grid_import_est_wh":0}},)"
    R"(7,{"start":"c","values":3},{"start":"d"}],"extras":{"round_trip_pct":90,"equivalent_cycles":1,"self_sufficiency_pct":82.6}})";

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

bool close_to(double a, double b) { return std::fabs(a - b) < 1e-6; }

}  // namespace

int main() {
  // the ranges
  CHECK(energy_ranges()[0].buckets * energy_ranges()[0].bucket_hours == 24);
  CHECK(energy_range_minutes(1) == 6 * 28 * 60);
  CHECK(energy_range_minutes(2) == 30 * 24 * 60);
  CHECK(energy_range_minutes(99) == 24 * 60);

  // the shape of the answer
  EnergyHistory h;
  CHECK(read_energy(kAnswer, h) == EnergyError::kNone);
  CHECK(h.step == "6h");
  CHECK(h.buckets.size() == 2);
  CHECK(h.skipped == 3);
  CHECK(h.coverage_pct == 90);
  CHECK(h.buckets[0].wh[static_cast<std::size_t>(EnergyField::kPv)] && close_to(*h.buckets[0].wh[0], 1000));
  CHECK(!h.buckets[0].wh[static_cast<std::size_t>(EnergyField::kGridImport)]);   // null is nobody's figure
  CHECK(h.buckets[1].wh[static_cast<std::size_t>(EnergyField::kGridImport)] && close_to(*h.buckets[1].wh[4], 0));
  CHECK(h.buckets[1].partial);
  CHECK(h.buckets[1].coverage_pct == 55);
  CHECK(h.totals[0] && close_to(*h.totals[0], 30000));
  CHECK(h.self_sufficiency_pct && close_to(*h.self_sufficiency_pct, 82.6));

  // what cannot be read leaves nothing
  CHECK(read_energy("not json", h) == EnergyError::kNotJson);
  CHECK(h.empty());
  CHECK(read_energy(R"({"kind":"inverter"})", h) == EnergyError::kShape);
  CHECK(read_energy(R"({"kind":"battery","buckets":[]})", h) == EnergyError::kShape);
  CHECK(read_energy(R"([1,2])", h) == EnergyError::kShape);
  CHECK(read_energy(std::string(armor::json::kMaxText + 1, ' '), h) == EnergyError::kTooBig);
  CHECK(read_energy(R"({"kind":"inverter","buckets":[]})", h) == EnergyError::kNone);
  CHECK(h.empty());
  CHECK(!h.self_sufficiency_pct);

  // a value out of range is nobody's figure; more periods than the limit lose the oldest
  CHECK(read_energy(R"({"kind":"inverter","buckets":[{"values":{"pv_wh":-5,"load_wh":2e12}}]})", h) == EnergyError::kNone);
  CHECK(h.buckets.size() == 1 && !h.buckets[0].wh[0] && !h.buckets[0].wh[1]);
  {
    std::string many = R"({"kind":"inverter","buckets":[)";
    for (int i = 0; i < 70; ++i) many += std::string(i ? "," : "") + R"({"values":{"pv_wh":)" + std::to_string(i) + "}}";
    many += "]}";
    CHECK(read_energy(many, h) == EnergyError::kNone);
    CHECK(h.buckets.size() == kMaxEnergyBuckets);
    CHECK(h.skipped == 70 - kMaxEnergyBuckets);
    CHECK(close_to(*h.buckets.back().wh[0], 69));
    CHECK(close_to(*h.buckets.front().wh[0], 70 - static_cast<int>(kMaxEnergyBuckets)));
  }

  // the bars
  CHECK(read_energy(kAnswer, h) == EnergyError::kNone);
  const EnergyPlot pv = make_energy_plot(h, 0);
  CHECK(pv.any && pv.kwh.size() == 2 && close_to(*pv.kwh[1], 4.0) && pv.total_kwh && close_to(*pv.total_kwh, 30.0));
  CHECK(pv.scale.low <= 0.0 && pv.scale.high >= 4.0);
  const EnergyPlot grid = make_energy_plot(h, 4);
  CHECK(grid.any && !grid.kwh[0] && grid.kwh[1]);
  CHECK(energy_tabs()[4].estimated && !energy_tabs()[0].estimated);
  const EnergyPlot none = make_energy_plot(EnergyHistory{}, 0);
  CHECK(!none.any && none.kwh.empty());
  CHECK(make_energy_plot(h, 99).kwh.size() == 2);

  // the text
  CHECK(format_energy(std::nullopt) == "--");
  CHECK(format_energy(3420.0) == "3.4 kWh");
  CHECK(format_energy(112400.0) == "112.4 kWh");

  // the link
  CHECK(energy_path(0) == "/api/v1/energy/history?kind=inverter&subject=total&step=1h");
  CHECK(energy_path(2) == "/api/v1/energy/history?kind=inverter&subject=total&step=24h");
  FakeServer server;
  server.answers[energy_path(1)] = HttpAnswer{200, kAnswer};
  server.answers[energy_path(0)] = HttpAnswer{200, kAnswer};   // says 6h when 1h was asked
  server.answers[energy_path(2)] = HttpAnswer{500, ""};
  EnergyHistory got;
  CHECK(fetch_energy(server.transport(), 1, got) == LinkResult::kOk);
  CHECK(got.range == 1 && got.buckets.size() == 2);
  CHECK(fetch_energy(server.transport(), 0, got) == LinkResult::kBadAnswer);
  CHECK(got.empty());
  CHECK(fetch_energy(server.transport(), 2, got) != LinkResult::kOk);

  // the demonstration answers read as a server's do, for every view
  for (std::size_t range = 0; range < kEnergyRangeCount; ++range) {
    EnergyHistory demo_history;
    CHECK(read_energy(demo::energy_answer(range), demo_history) == EnergyError::kNone);
    CHECK(demo_history.buckets.size() == static_cast<std::size_t>(energy_ranges()[range].buckets));
    CHECK(demo_history.step == energy_ranges()[range].step);
    CHECK(demo_history.totals[0] && *demo_history.totals[0] > 0.0);
    CHECK(demo_history.self_sufficiency_pct);
    CHECK(!demo_history.buckets[0].wh[4]);
    CHECK(demo_history.buckets.back().partial);
    CHECK(make_energy_plot(demo_history, 0).any);
  }

  FINISH("test_energy_data");
}
