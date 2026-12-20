// ARMOR-NODE-SOLAR-HMI - the newer firmware of the screen taken from ARMOR-SERVER, asked by a person: looked for, and installed through the same checks and the same two slots as any
// other update (core/update_policy.hpp: signed with the key of the releases, this program, this board, newer). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <string>

#include "panel_config.hpp"

namespace armor::solarhmi::serverfw {

struct Status {
  std::string state;     // "", "looking", "none", "found", "installing", "restarting" or "failed:<reason>"
  std::string version;   // the one found
};
Status status();

// Both start a task of their own; false while one is under way or an install runs. `install` takes what the server holds now (it is asked again).
bool look(const PanelConfig& config);
bool install(const PanelConfig& config);

}  // namespace armor::solarhmi::serverfw
