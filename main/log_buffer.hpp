// ARMOR-NODE-SOLAR-HMI - the last kilobytes of the log, kept in the external RAM for the web pages (core/log_ring.hpp). The serial console goes on as before. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstdint>
#include <string>

namespace armor::solarhmi::logbuf {

// Hooks the log of ESP-IDF. Without external RAM nothing is kept and read() is empty. Call once, early.
void start();

// The text since position `from`, without passwords, and the position to ask from next.
std::string read(std::uint32_t from, std::uint32_t& next);

// All that is kept (not only the last piece read() gives at once), without passwords: for the export to the card.
std::string read_all();

}  // namespace armor::solarhmi::logbuf
