// ARMOR-NODE-SOLAR-HMI host tests - what is done with the contents of the core dump partition.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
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
  FINISH("test_crash_store");
}
