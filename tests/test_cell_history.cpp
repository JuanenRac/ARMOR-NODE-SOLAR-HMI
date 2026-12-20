// ARMOR-NODE-SOLAR-HMI host tests - the history of the cells of one battery as the screen reads it from the server (GET /api/v1/panel/solar/history with `module`): the shape of the answer,
// the values that are missing or out of range, the cuts and answers that cannot be read, the path and the reading of the link, and the arithmetic of the small chart of each cell.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "cell_chart_model.hpp"
#include "cell_history.hpp"
#include "check.hpp"
#include "plant.hpp"
#include "server_link.hpp"

using namespace armor::solarhmi;

namespace {

// An answer as ARMOR-SERVER gives it for one battery: what its store records of each sample, the temperature of the battery and the voltage of each cell. The third sample does not say its
// third cell.
const char* const kServerAnswer =
    R"({"node_id":"solar-1","device":"pack-1","kind":"battery","minutes":60,"module":2,"every_s":30,"retention_days":30,"samples":[)"
    R"({"t":1800000000000,"voltage_v":49.7,"current_a":1.2,"power_w":59.64,"soc_percent":70,"temperature_c":21.5,"cell_min_v":3.3,"cell_max_v":3.32,"delta_mv":20,"cell1":3.3,"cell2":3.32,"cell3":3.31},)"
    R"({"t":1800000060000,"voltage_v":49.7,"current_a":1.2,"power_w":59.64,"soc_percent":70,"temperature_c":21.6,"cell_min_v":3.301,"cell_max_v":3.321,"delta_mv":20,"cell1":3.301,"cell2":3.321,"cell3":3.311},)"
    R"({"t":1800000120000,"voltage_v":49.7,"current_a":1.2,"power_w":59.64,"soc_percent":70,"temperature_c":21.7,"cell_min_v":3.302,"cell_max_v":3.322,"delta_mv":20,"cell1":3.302,"cell2":3.322}]})";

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

bool close_to(double a, double b) { return std::fabs(a - b) < 1e-4; }

// A sample of an answer: its time, the temperature (or none) and the cells.
std::string sample(long long t, const char* temperature, const std::vector<double>& cells) {
  std::string out = "{\"t\":" + std::to_string(t);
  if (temperature != nullptr) out += std::string(",\"temperature_c\":") + temperature;
  for (std::size_t i = 0; i < cells.size(); ++i) out += ",\"cell" + std::to_string(i + 1) + "\":" + std::to_string(cells[i]);
  return out + "}";
}

std::string answer_of(const std::vector<std::string>& samples, int module = 2) {
  std::string out = "{\"node_id\":\"n\",\"device\":\"d\",\"kind\":\"battery\",\"minutes\":60,\"module\":" + std::to_string(module) + ",\"samples\":[";
  for (std::size_t i = 0; i < samples.size(); ++i) out += (i == 0 ? "" : ",") + samples[i];
  return out + "]}";
}

// How many times the line of a chart breaks: it has a value, then none, then a value again.
int holes(const std::vector<Reading>& bins) {
  int found = 0;
  bool seen = false, missing = false;
  for (const Reading& value : bins) {
    if (value) {
      if (seen && missing) { ++found; missing = false; }
      seen = true;
    } else if (seen) {
      missing = true;
    }
  }
  return found;
}

}  // namespace

int main() {
  // ---- the answer of the server, as it is ----
  CellHistory history;
  CHECK(read_cell_history(kServerAnswer, history) == CellHistoryError::kNone);
  CHECK(history.node == "solar-1" && history.device == "pack-1" && history.module == 2 && history.minutes == 60);
  CHECK(history.cells == 3 && history.points() == 3 && history.skipped == 0 && !history.empty());
  CHECK(history.t_ms[0] == 1800000000000LL && history.t_ms[2] == 1800000120000LL);
  CHECK(close_to(history.volt(0, 0), 3.3) && close_to(history.volt(0, 1), 3.32) && close_to(history.volt(1, 2), 3.311));
  CHECK(!has_value(history.volt(2, 2)));   // the cell a sample does not say is not a zero
  CHECK(close_to(history.temperature_c[0], 21.5) && close_to(history.temperature_c[2], 21.7));
  CHECK(history.volts.size() == history.points() * history.cells && history.temperature_c.size() == history.points());

  // ---- what cannot be read ----
  CellHistory bad;
  CHECK(read_cell_history("not json", bad) == CellHistoryError::kNotJson && bad.empty());
  CHECK(read_cell_history("{\"samples\":3}", bad) == CellHistoryError::kShape && bad.empty());
  CHECK(read_cell_history("[1,2]", bad) == CellHistoryError::kShape);
  CHECK(read_cell_history(std::string(70 * 1024, ' '), bad) == CellHistoryError::kTooBig && bad.empty());
  {   // a sample without a time, one that goes back in time and one that is not an object are skipped and counted; the rest is kept
    const std::string text = answer_of({sample(1000, "20", {3.3}), "{\"cell1\":3.3}", sample(500, "20", {3.3}), "7", sample(2000, "21", {3.31})});
    CellHistory skipped;
    CHECK(read_cell_history(text, skipped) == CellHistoryError::kNone);
    CHECK(skipped.points() == 2 && skipped.skipped == 3 && skipped.t_ms[0] == 1000 && skipped.t_ms[1] == 2000);
  }
  {   // a value out of the range of the contract is not there; so is a cell beyond the 32 the server records and a text where a number should be
    CellHistory odd;
    const std::string text = "{\"node_id\":\"n\",\"device\":\"d\",\"module\":1,\"samples\":[{\"t\":1,\"temperature_c\":900,\"cell1\":11.0,\"cell2\":\"3.3\",\"cell3\":3.3,\"cell33\":3.3}]}";
    CHECK(read_cell_history(text, odd) == CellHistoryError::kNone);
    CHECK(odd.cells == 3 && odd.points() == 1);
    CHECK(!has_value(odd.volt(0, 0)) && !has_value(odd.volt(0, 1)) && close_to(odd.volt(0, 2), 3.3) && !has_value(odd.temperature_c[0]));
  }
  {   // a sample without any cell: nothing to chart, and no cell is made up
    CellHistory none;
    CHECK(read_cell_history(answer_of({sample(1, "20", {}), sample(2, "20", {})}), none) == CellHistoryError::kNone);
    CHECK(none.cells == 0 && none.points() == 2 && none.volts.empty());
    CHECK(!make_cell_plots(none, 60, Thresholds{}).any);
  }
  {   // more samples than a screen takes: the newest are kept
    std::vector<std::string> samples;
    for (int i = 0; i < 250; ++i) samples.push_back(sample(1000 + i, "20", {3.3}));
    CellHistory many;
    CHECK(read_cell_history(answer_of(samples), many) == CellHistoryError::kNone);
    CHECK(many.points() == kMaxCellPoints && many.skipped == 50 && many.t_ms.front() == 1050 && many.t_ms.back() == 1249);
  }
  {   // the highest of the cells that are named, not the number of the first sample
    CellHistory grow;
    CHECK(read_cell_history(answer_of({sample(1, nullptr, {3.3}), sample(2, nullptr, {3.3, 3.31, 3.32, 3.33})}), grow) == CellHistoryError::kNone);
    CHECK(grow.cells == 4 && !has_value(grow.volt(0, 3)) && close_to(grow.volt(1, 3), 3.33) && !has_value(grow.temperature_c[0]));
  }

  // ---- the path and the link ----
  CHECK(cell_history_path("solar-1", "pack-1", 2, 60) == "/api/v1/panel/solar/history?node=solar-1&device=pack-1&minutes=60&module=2");
  CHECK(cell_history_path("solar-1", "pack-1", 32, 99999).find("&minutes=43200&module=32") != std::string::npos);
  CHECK(cell_history_path("solar-1", "pack-1", 0, 60).empty() && cell_history_path("solar-1", "pack-1", 33, 60).empty() && cell_history_path("solar-1", "pack-1", -1, 60).empty());
  CHECK(cell_history_path("", "pack-1", 1, 60).empty() && cell_history_path("solar-1", "pack/1", 1, 60).empty() && cell_history_path("solar-1", "_pack", 1, 60).empty());
  {
    FakeServer server;
    server.answers[cell_history_path("solar-1", "pack-1", 2, 60)] = {200, kServerAnswer};
    CellHistory read;
    CHECK(fetch_cell_history(server.transport(), "solar-1", "pack-1", 2, 60, read) == LinkResult::kOk);
    CHECK(read.module == 2 && read.minutes == 60 && read.cells == 3 && server.asked.size() == 1);
    // an answer about another battery, or another device, is never taken for this one
    CHECK(fetch_cell_history(server.transport(), "solar-1", "pack-1", 3, 60, read) == LinkResult::kRefused || read.empty());
    server.answers[cell_history_path("solar-1", "pack-1", 3, 60)] = {200, kServerAnswer};
    CHECK(fetch_cell_history(server.transport(), "solar-1", "pack-1", 3, 60, read) == LinkResult::kBadAnswer && read.empty());
    server.answers[cell_history_path("solar-1", "pack-9", 2, 60)] = {200, kServerAnswer};
    CHECK(fetch_cell_history(server.transport(), "solar-1", "pack-9", 2, 60, read) == LinkResult::kBadAnswer && read.empty());
    // why it was not read
    server.answers[cell_history_path("solar-1", "pack-2", 1, 60)] = {403, ""};
    server.answers[cell_history_path("solar-1", "pack-3", 1, 60)] = {401, ""};
    server.answers[cell_history_path("solar-1", "pack-4", 1, 60)] = {0, ""};
    server.answers[cell_history_path("solar-1", "pack-5", 1, 60)] = {200, "<html>"};
    server.answers[cell_history_path("solar-1", "pack-6", 1, 60)] = {500, ""};
    CHECK(fetch_cell_history(server.transport(), "solar-1", "pack-2", 1, 60, read) == LinkResult::kNotAllowed);
    CHECK(fetch_cell_history(server.transport(), "solar-1", "pack-3", 1, 60, read) == LinkResult::kSignIn);
    CHECK(fetch_cell_history(server.transport(), "solar-1", "pack-4", 1, 60, read) == LinkResult::kNoServer);
    CHECK(fetch_cell_history(server.transport(), "solar-1", "pack-5", 1, 60, read) == LinkResult::kBadAnswer);
    CHECK(fetch_cell_history(server.transport(), "solar-1", "pack-6", 1, 60, read) == LinkResult::kRefused);
    // a name or a number the route would not take is not asked at all
    const std::size_t before = server.asked.size();
    CHECK(fetch_cell_history(server.transport(), "solar-1", "pack-1", 40, 60, read) == LinkResult::kRefused && server.asked.size() == before);
  }

  // ---- the charts of the cells ----
  Thresholds limits;   // 3.55 V and 2.90 V as the limits of a cell
  const CellPlots plots = make_cell_plots(history, 2, limits);
  CHECK(plots.any && plots.tiles.size() == 4);   // three cells and the temperature of the battery
  CHECK(!plots.tiles[0].temperature && plots.tiles[0].cell == 0 && plots.tiles[2].cell == 2 && plots.tiles[3].temperature);
  CHECK(plots.window.to_ms == 1800000120000LL && plots.window.span() == 120000);
  for (const CellTile& tile : plots.tiles) CHECK(tile.bins.size() == kBins && tile.stats.any && !tile.fault);
  CHECK(close_to(plots.tiles[1].stats.min, 3.32) && close_to(plots.tiles[1].stats.max, 3.322) && close_to(plots.tiles[1].stats.last, 3.322));
  CHECK(close_to(plots.tiles[3].stats.last, 21.7) && close_to(plots.tiles[3].stats.min, 21.5));
  // one scale for every cell, round numbers around all of them
  CHECK(plots.volts.low <= 3.3 + 1e-6 && plots.volts.high >= 3.322 - 1e-6 && plots.volts.high > plots.volts.low);
  CHECK(plots.temperature.low <= 21.5 + 1e-6 && plots.temperature.high >= 21.7 - 1e-6);
  // the limit near the readings is drawn; the one that is far from them is not (it would flatten every line)
  CHECK(plots.lines.size() == 1 && close_to(plots.lines[0].value, limits.cell_high_v) && plots.lines[0].bad);
  // a cell that has not said its last value keeps its line up to its last real sample, and no further
  CHECK(plots.tiles[2].stats.any && close_to(plots.tiles[2].stats.last, 3.311));
  std::size_t last_bin = 0;
  for (std::size_t bin = 0; bin < kBins; ++bin)
    if (plots.tiles[2].bins[bin]) last_bin = bin;
  CHECK(last_bin > 0 && last_bin < kBins - 1);

  {   // a cell whose latest voltage is outside the limits is a fault of that cell
    CellHistory sag;
    CHECK(read_cell_history(answer_of({sample(1800000000000LL, "20", {3.3, 3.3, 3.3}), sample(1800000060000LL, "20", {3.3, 3.3, 2.85})}), sag) == CellHistoryError::kNone);
    const CellPlots faulty = make_cell_plots(sag, 60, limits);
    CHECK(!faulty.tiles[0].fault && !faulty.tiles[1].fault && faulty.tiles[2].fault);
    CHECK(faulty.lines.size() == 2);   // both limits are near now
    limits.cell_low_v = 2.80;          // the limits are the screen's settings, not constants of the chart
    CHECK(!make_cell_plots(sag, 60, limits).tiles[2].fault);
  }
  {   // a stretch without samples is a gap in the line, not a straight line over it
    std::vector<std::string> samples;
    for (int i = 0; i < 4; ++i) samples.push_back(sample(1800000000000LL + i * 1000, "20", {3.30 + 0.001 * i}));
    for (int i = 0; i < 4; ++i) samples.push_back(sample(1800000100000LL + i * 1000, "20", {3.31 + 0.001 * i}));
    CellHistory gap;
    CHECK(read_cell_history(answer_of(samples), gap) == CellHistoryError::kNone);
    const CellPlots broken = make_cell_plots(gap, 2, limits);
    CHECK(holes(broken.tiles[0].bins) >= 1);
    CHECK(holes(plots.tiles[0].bins) == 0);
  }
  {   // no temperature said: no chart of it
    CellHistory cold;
    CHECK(read_cell_history(answer_of({sample(1, nullptr, {3.3, 3.31}), sample(2, nullptr, {3.3, 3.31})}), cold) == CellHistoryError::kNone);
    const CellPlots cells_only = make_cell_plots(cold, 60, limits);
    CHECK(cells_only.tiles.size() == 2 && !cells_only.tiles[0].temperature && !cells_only.tiles[1].temperature);
  }
  CHECK(make_cell_plots(CellHistory{}, 60, limits).tiles.empty());

  // ---- the made-up installation of the simulator is read as an answer of the server ----
  CellHistory made;
  CHECK(read_cell_history(sim::cell_history_answer(sim::Scenario::kNormal, 1, 360), made) == CellHistoryError::kNone);
  CHECK(made.cells == static_cast<std::size_t>(sim::kCells) && made.points() == 96 && made.module == 1 && made.device == "stack-1");
  const CellPlots normal = make_cell_plots(made, 360, Thresholds{});
  CHECK(normal.tiles.size() == static_cast<std::size_t>(sim::kCells) + 1);
  for (const CellTile& tile : normal.tiles) CHECK(!tile.fault);
  CellHistory low;
  CHECK(read_cell_history(sim::cell_history_answer(sim::Scenario::kLowCharge, 1, 1440), low) == CellHistoryError::kNone);
  const CellPlots giving_way = make_cell_plots(low, 1440, Thresholds{});
  CHECK(giving_way.tiles[6].fault);   // the seventh cell is the one that gives way
  int faulty_cells = 0;
  for (const CellTile& tile : giving_way.tiles)
    if (tile.fault) ++faulty_cells;
  CHECK(faulty_cells == 1);
  CellHistory silent;
  CHECK(read_cell_history(sim::cell_history_answer(sim::Scenario::kNodeSilent, 1, 1440), silent) == CellHistoryError::kNone);
  CHECK(holes(make_cell_plots(silent, 1440, Thresholds{}).tiles[0].bins) >= 1);

  FINISH("test_cell_history");
}
