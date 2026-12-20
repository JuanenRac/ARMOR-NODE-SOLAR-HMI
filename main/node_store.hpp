// ARMOR-NODE-SOLAR-HMI - the two things main/tls_cert.cpp (shared with the field nodes) asks of the flash: one named blob each. Written in main/store.cpp, where the private key is sealed.
// NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <string>

namespace armor::store {

bool blob_read(const char* key, std::string& out);        // false when it is not there or cannot be read
bool blob_write(const char* key, const std::string& value);

}  // namespace armor::store
