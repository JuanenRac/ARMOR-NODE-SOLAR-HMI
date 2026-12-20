// ARMOR-NODE-SOLAR-HMI - at start: a kept core dump is told in the log (and left where it is), leftover data in its place is erased; how the run before ended and what memory is left. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <string>

namespace armor::solarhmi::crash {

void report_at_start();   // also says how the run before ended and starts counting the allocations that fail
// Every few seconds: keeps where the memory is, for the next start, and warns when an allocation has failed since the last call.
void watch(unsigned uptime_s);
// The memory a network radio needs, for the periodic line of the log.
std::string memory_line();
// The same with more detail (internal and external RAM, free and largest block), for the log of the Wi-Fi sampling.
std::string memory_detail();
// Diagnostic (diag.heap on): walks every heap and logs the first corrupt block it finds; false when one is corrupt. It takes a moment and stops the other tasks while it walks.
bool heap_check();
// The screen stopped being drawn: notes it for the next start and stops the chip, which keeps a core dump.
void screen_stuck();
// "" when the run before ended as asked; otherwise how it ended, short and in plain ASCII, for the About page.
std::string last_end();

}  // namespace armor::solarhmi::crash
