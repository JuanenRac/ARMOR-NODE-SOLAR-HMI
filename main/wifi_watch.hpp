// ARMOR-NODE-SOLAR-HMI - the task that moves the radio to the backup network and back (core/wifi_fallback.hpp). Only in the images with Wi-Fi. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include "panel_config.hpp"

namespace armor::solarhmi::wifiwatch {

// Starts watching when the radio is on and a backup network is set. `config` is the one the screen started with (a change takes a restart).
void start(const PanelConfig& config);

// "" without a backup network; otherwise "main" or "backup": which of the two is asked for now.
const char* using_network();

}  // namespace armor::solarhmi::wifiwatch
