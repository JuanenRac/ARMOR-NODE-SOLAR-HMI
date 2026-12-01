// ARMOR-NODE-SOLAR-HMI - an update over the network, asked from the serial console while the option "update" is on: the image goes to the other application slot and is set to start only if
// core/update_policy.hpp accepts it (signed with the key of the A.R.M.O.R. releases, for this board, newer than the one that runs). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <string>

#include "update_progress.hpp"

namespace armor::solarhmi::ota {

// Blocks for as long as the download takes. "" when the new image is set to start at the next restart; otherwise a short reason.
std::string install(const std::string& url);

// How far the install that is under way has gone (idle when none is). May be asked from any task: the screen draws it from its own.
update_progress::Progress progress();

// True once after a start that followed an install given up by the watch (core/update_progress.hpp).
bool last_install_stalled();

// The name of the build that runs (core/update_policy.hpp: board_name), as the images of a release are named: "jc1060-rev3-newpanel-wifi".
std::string board();

// Tells the boot loader that the image that runs is good, so that it is not rolled back. Does nothing for an image written by cable.
void confirm_running();

}  // namespace armor::solarhmi::ota
