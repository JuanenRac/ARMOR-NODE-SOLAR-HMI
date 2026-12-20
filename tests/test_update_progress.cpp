// ARMOR-NODE-SOLAR-HMI host tests - how far an update has gone: the percentage only when the size is known.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "check.hpp"
#include "update_progress.hpp"

using namespace armor::solarhmi::update_progress;

int main() {
  CHECK(percent(0, 0) == -1);
  CHECK(percent(500, 0) == -1);
  CHECK(percent(0, 1000) == 0);
  CHECK(percent(999, 1000) == 99);   // 100 only when every byte is in
  CHECK(percent(1000, 1000) == 100);
  CHECK(percent(2000, 1000) == 100);
  CHECK(percent(3000000000u, 4000000000u) == 75);   // no overflow

  CHECK(total_of(-1) == 0);
  CHECK(total_of(0) == 0);
  CHECK(total_of(1800000) == 1800000u);
  CHECK(total_of(0x100000000LL) == 0);

  CHECK(figure({Phase::kDownload, 420, 1000}) == "42 %");
  CHECK(figure({Phase::kDownload, 524288, 0}) == "512 KB");
  CHECK(figure({Phase::kDownload, 0, 0}).empty());
  CHECK(figure({Phase::kVerify, 1000, 1000}).empty());
  CHECK(figure(Progress{}).empty());

  CHECK(filled({Phase::kDownload, 500, 1000}, 800) == 400);
  CHECK(filled({Phase::kDownload, 500, 0}, 800) == -1);
  CHECK(filled({Phase::kVerify, 1000, 1000}, 800) == -1);
  CHECK(filled(Progress{}, 800) == -1);
  // the watch
  CHECK(!given_up(1000, 1000, 1000));
  CHECK(!given_up(1000, 5000, 5000 + kStallMs - 1));
  CHECK(given_up(1000, 5000, 5000 + kStallMs));
  CHECK(given_up(1000, 1000 + kTotalMs - 10, 1000 + kTotalMs));   // moving, but for too long
  CHECK(!given_up(0xFFFFF000u, 0xFFFFF000u, 0x00000100u));        // the counter wrapped
  FINISH("test_update_progress");
}
