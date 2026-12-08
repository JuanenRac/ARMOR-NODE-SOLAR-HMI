// ARMOR-NODE-SOLAR-HMI host tests - no moving mark of a page is drawn over a word or an icon (core/screen_layout.hpp).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <cstdio>

#include "check.hpp"
#include "screen_layout.hpp"

using namespace armor::solarhmi::layout;

int main() {
  std::size_t found = 0;
  auto bank = overlaps(kBankHead, found);
  for (std::size_t i = 0; i + 1 < found; i += 2) std::printf("bank head: %s over %s\n", bank[i], bank[i + 1]);
  CHECK(found == 0);
  auto inverter = overlaps(kInverterCard, found);
  for (std::size_t i = 0; i + 1 < found; i += 2) std::printf("inverter card: %s over %s\n", inverter[i], inverter[i + 1]);
  CHECK(found == 0);
  // the guard itself: the old width of the maker (540 from x 92) went under the dots that go round
  constexpr std::array<Rect, 2> old_head = {{{"maker", 92, 44, 540, 24, false}, {"orbit", kBankOrbitX, kBankOrbitY, 20, 20, true}}};
  overlaps(old_head, found);
  CHECK(found == 2);
  // a halo may light only the mark it is meant to glow behind
  constexpr std::array<Rect, 2> glow = {{{"halo", 0, 0, 30, 30, true, "mark"}, {"mark", 10, 10, 50, 20, false}}};
  overlaps(glow, found);
  CHECK(found == 0);
  FINISH("screen_layout");
}
