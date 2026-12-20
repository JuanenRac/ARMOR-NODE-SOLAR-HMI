// ARMOR-NODE-SOLAR-HMI - what the battery service mode keeps in flash: the book of its sessions (core/service_session.hpp, as JSON), so that a restart goes on where it was. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <string>

namespace armor::solarhmi::service_store {

// The book as it was saved; "" when there is none (or it is too big to be ours).
std::string load();
// Saves the book, replacing the last one; an empty text erases it. False when it did not fit or the flash refused it.
bool save(const std::string& json);

}  // namespace armor::solarhmi::service_store
