// ARMOR-NODE-SOLAR-HMI - what the screen keeps in flash (core/panel_config.hpp), in the settings partition. Its passwords and the salt and hash of the PIN are sealed with a key kept in
// another partition of the same chip: that keeps them out of a copy of the settings, not from somebody who holds the board and reads the whole flash. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <cstdint>

#include "auth.hpp"
#include "panel_config.hpp"
#include "pin_gate.hpp"

namespace armor::solarhmi::store {

// False when the settings partition or the key cannot be used: the screen then runs with the empty settings and saves nothing.
bool start();

PanelConfig load_config();
bool save_config(const PanelConfig& config);

// The record of the PIN. A record that is there and cannot be read comes back as a PIN that nothing opens ("pin forget" on the console clears it).
PinRecord load_pin();
bool save_pin(const PinRecord& record);

// The account of the web access: only the salted hash of its password, sealed. Nothing stored gives no account.
auth::UserStore load_web_account();
bool save_web_account(const auth::UserStore& users);

// Erases the settings, the PIN, the web account and the certificate.
// What is kept about an application slot (core/slot_trust.hpp), "" when nothing.
std::string load_slot_record(const std::string& label);
bool save_slot_record(const std::string& label, const std::string& text);
bool forget();

// Random bytes of the chip, with its noise source switched on while they are made.
void random_bytes(std::uint8_t* out, std::size_t size);

}  // namespace armor::solarhmi::store
