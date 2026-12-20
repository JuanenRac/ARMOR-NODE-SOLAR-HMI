// ARMOR-NODE-SOLAR-HMI - what is read of the board for the web pages (core/web_board.hpp) and the core dump of the last crash. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>

#include "web_board.hpp"

namespace armor::solarhmi::board_info {

// The chips, memory, temperature, interfaces and slots. The caller adds what only it knows (variant, clock, server).
web::Board read();

// The radio chip alone (asking the ESP32-C6 may wait for its answer the first time), with the facts of its update.
web::Radio radio_now();

// The size in bytes of the core dump kept in flash, 0 when there is none.
std::size_t dump_size();
// `size` bytes of the dump from `offset`. False when they could not be read.
bool dump_read(std::size_t offset, void* into, std::size_t size);
bool dump_erase();

}  // namespace armor::solarhmi::board_info
