// ARMOR-NODE-SOLAR-HMI host tests - what is done with the contents of the core dump partition.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "check.hpp"
#include "crash_store.hpp"

using namespace armor::solarhmi::crash;

int main() {
  constexpr std::uint32_t kSize = 0x20000;
  CHECK(found(0xFFFFFFFFu, kSize, false) == Found::kNothing);   // erased
  CHECK(found(655370u, kSize, false) == Found::kRubbish);       // longer than the partition
  CHECK(found(655370u, kSize, true) == Found::kRubbish);
  CHECK(found(0, kSize, false) == Found::kRubbish);
  CHECK(found(4096, kSize, false) == Found::kRubbish);          // a believable size, a bad content
  CHECK(found(4096, kSize, true) == Found::kDump);              // kept: it is the evidence of a crash
  RunRecord run{};
  CHECK(!holds(run));                                           // memory after a power on: all zeros
  run = RunRecord{0, 125, 100 * 1024, 40 * 1024, 8 * 1024, 3, 1536, 0};
  seal(run);
  CHECK(holds(run));
  CHECK(run_text(run) == "ran 125 s; internal free 100 KB (least 40 KB), largest DMA block 8 KB, 3 allocations failed (the last of 1536 bytes)");
  run.uptime_s = 126;                                           // changed behind the seal: not believed
  CHECK(!holds(run));
  FINISH("test_crash_store");
}
