// ARMOR-NODE-SOLAR-HMI - the files of the settings on the microSD card, in /settings: listed, written and read. What a file holds is core/config_backup.hpp. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <string>
#include <vector>

#include "panel_config.hpp"

namespace armor::solarhmi::configsd {

bool ready();                       // the card is switched on and mounted
std::vector<std::string> list();    // the names of the settings files, in order
// Writes the settings to a new file (an old one is never written over), with the passwords only when a passphrase is given. "" or why not: "card", "short_passphrase", "write".
std::string save(const PanelConfig& config, const std::string& passphrase);
bool read(const std::string& name, std::string& text);

}  // namespace armor::solarhmi::configsd
