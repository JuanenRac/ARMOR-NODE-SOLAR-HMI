// ARMOR-NODE-SOLAR-HMI - at start: a kept core dump is told in the log (and left where it is), leftover data in its place is erased; how the run before ended and what memory is left. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <string>

namespace armor::solarhmi::crash {

void report_at_start();   // also says how the run before ended and starts counting the allocations that fail
// Every few seconds: keeps where the memory is, for the next start, and warns when an allocation has failed since the last call.
void watch(unsigned uptime_s);
// The memory a network radio needs, for the periodic line of the log.
std::string memory_line();
// "" when the run before ended as asked; otherwise how it ended, short and in plain ASCII, for the About page.
std::string last_end();

}  // namespace armor::solarhmi::crash
