// ARMOR-NODE-SOLAR-HMI host tests - how much of the internal memory the data of the screen takes. On the board an allocation of up to CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL bytes goes to the
// internal RAM (the one the radio, the TLS and the transfers need) and a bigger one to the external RAM. This test counts, with the value of sdkconfig.defaults, the bytes that stay
// allocated at or below that size while the screen holds the biggest installation it is meant for, three copies of it as the firmware does (the link, the view handed to the screen and
// the screen's own). The numbers are those of a computer (64 bits, so a little above the board's), not a measurement on the board.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string>

#include "cell_chart_model.hpp"
#include "check.hpp"
#include "demo_plant.hpp"
#include "energy_data.hpp"
#include "plant.hpp"
#include "solar_data.hpp"
#include "web_api.hpp"

namespace {
std::size_t g_internal_live = 0;
struct Header {
  std::size_t size;
  std::size_t padding;   // keeps the data aligned to 16
};
}  // namespace

void* operator new(std::size_t size) {
  auto* header = static_cast<Header*>(std::malloc(sizeof(Header) + size));
  if (header == nullptr) std::abort();
  header->size = size;
  if (size <= SOLAR_ALWAYSINTERNAL) g_internal_live += size;
  return header + 1;
}
void operator delete(void* memory) noexcept {
  if (memory == nullptr) return;
  Header* header = static_cast<Header*>(memory) - 1;
  if (header->size <= SOLAR_ALWAYSINTERNAL) g_internal_live -= header->size;
  std::free(header);
}
void operator delete(void* memory, std::size_t) noexcept { operator delete(memory); }

using namespace armor::solarhmi;

namespace {

// The counters a Pylontech module prints, as the server hands them to a screen.
const char* const kCounters[] = {"bat_ov_times",  "bat_hv_times",  "bat_lv_times",  "bat_uv_times",      "bat_slp_times",      "pwr_ov_times",   "pwr_hv_times",  "pwr_lv_times",
                                 "pwr_uv_times",  "pwr_slp_times", "coc_times",     "coc2_times",        "doc_times",          "doc2_times",     "sc_times",      "cot_times",
                                 "cut_times",     "dot_times",     "dut_times",     "cht_times",         "clt_times",          "dht_times",      "dlt_times",     "shut_times",
                                 "reset_times",   "rv_times",      "input_ov_times", "lifealarm_times",  "bmicerr_times",      "system_error_times", "charge_cnt", "discharge_cnt"};

// One stack of 8 modules of 15 cells, as a gateway with eight batteries of 24 V sends it.
std::string stack_entry(int n) {
  std::string out = R"({"node_id":"solar-1","device":"stack-)" + std::to_string(n) + R"(","kind":"battery","stale":false,"reading":{"soc_percent":60,"stack":[)";
  for (int m = 1; m <= 8; ++m) {
    out += std::string(m == 1 ? "" : ",") + R"({"n":)" + std::to_string(m) + R"(,"present":true,"voltage_v":26.1,"model":"UP2500","state":"Charge","temperatures_c":[21,22,23,24,25],"cells_v":[)";
    for (int c = 0; c < 8; ++c) out += std::string(c == 0 ? "" : ",") + "3.301";
    out += R"(],"counters":{)";
    bool first = true;
    for (const char* name : kCounters) {
      out += std::string(first ? "" : ",") + "\"" + name + "\":12";
      first = false;
    }
    out += "}}";
  }
  return out + "]}}";
}

}  // namespace

int main() {
  // the installation: two gateways with a stack of eight batteries each (16 modules)
  const std::string answer = R"({"devices":[)" + stack_entry(1) + "," + stack_entry(2) + R"(],"totals":{}})";
  const std::size_t before = g_internal_live;
  {
    Snapshot link;
    CHECK(read_snapshot(answer, link) == ReadError::kNone);
    CHECK(link.batteries.size() == 2 && link.batteries[0].stack.size() == 8 && link.batteries[0].stack[0].counters.size() == 32);
    const Snapshot view = link;     // the copy handed to the screen
    const Snapshot screen = view;   // the screen's own
    CHECK(view.batteries.size() == screen.batteries.size());
    const std::size_t held = g_internal_live - before;
    std::printf("internal bytes held by three copies of 16 modules (allocations up to %d bytes): %zu\n", static_cast<int>(SOLAR_ALWAYSINTERNAL), held);
    CHECK(held <= 32 * 1024);   // the budget of the screen's data in the internal RAM
    // the web access keeps the stacks of its two servers in the internal RAM too (their tasks write to flash)
    const std::size_t web_stacks = web::kStackBytes + web::kPlainStackBytes;
    std::printf("internal bytes of the stacks of the two web servers: %zu\n", web_stacks);
    CHECK(web_stacks <= 31 * 1024);
    CHECK(held + web_stacks <= 64 * 1024);
    // the HTTPS server only starts when, after its stack, at least as much as the data of the screen stays free
    CHECK(web::kStartFloor >= web::kStackBytes + 32 * 1024);
    CHECK(web::kPlainFloor >= web::kPlainStackBytes + 16 * 1024);
  }
  {   // the history of the cells of one battery: fifteen cells over ninety-six samples, read and charted. Its lists and its charts are far bigger than the limit, so they live in the external RAM
    const std::string answer = armor::solarhmi::sim::cell_history_answer(armor::solarhmi::sim::Scenario::kNormal, 1, 360);
    const std::size_t start = g_internal_live;
    {
      CellHistory cells;
      CHECK(read_cell_history(answer, cells) == CellHistoryError::kNone && cells.cells == 15 && cells.points() == 96);
      const CellPlots plots = make_cell_plots(cells, 360, Thresholds{});
      CHECK(plots.tiles.size() == 16);
      const std::size_t held = g_internal_live - start;
      std::printf("internal bytes held by the history of 15 cells and their 16 charts (allocations up to %d bytes): %zu\n", static_cast<int>(SOLAR_ALWAYSINTERNAL), held);
      CHECK(held <= 1024);
    }
    CHECK(g_internal_live == start);
  }
  {   // the energy the server counted: twenty-eight periods of six hours, read and charted
    const std::string answer = armor::solarhmi::demo::energy_answer(1);
    const std::size_t start = g_internal_live;
    {
      EnergyHistory energy;
      CHECK(read_energy(answer, energy) == EnergyError::kNone && energy.buckets.size() == 28);
      const EnergyPlot plot = make_energy_plot(energy, 0);
      CHECK(plot.kwh.size() == 28);
      const std::size_t held = g_internal_live - start;
      std::printf("internal bytes held by the energy of 28 periods and its bars (allocations up to %d bytes): %zu\n", static_cast<int>(SOLAR_ALWAYSINTERNAL), held);
      CHECK(held <= 1024);
    }
    CHECK(g_internal_live == start);
  }
  CHECK(g_internal_live == before);   // and nothing is left behind

  FINISH("test_memory_budget");
}
