// ARMOR-NODE-SOLAR-HMI - at start: a kept core dump is told in the log (and left where it is), leftover data in its place is erased. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once

namespace armor::solarhmi::crash {

void report_at_start();

}  // namespace armor::solarhmi::crash
