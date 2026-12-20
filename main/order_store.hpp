// ARMOR-NODE-SOLAR-HMI - what the screen keeps in flash of the history of its orders (core/order_log.hpp, as JSON). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <string>

namespace armor::solarhmi::order_store {

// The history as it was saved; "" when there is none (or it is too big to be ours).
std::string load();
// Replaces the saved history. False when it did not fit or the flash refused it.
bool save(const std::string& json);

}  // namespace armor::solarhmi::order_store
