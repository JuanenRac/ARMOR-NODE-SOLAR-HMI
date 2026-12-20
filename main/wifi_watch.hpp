// ARMOR-NODE-SOLAR-HMI - the task that moves the radio to the backup network and back (core/wifi_fallback.hpp). Only in the images with Wi-Fi. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <string>

#include "panel_config.hpp"

namespace armor::solarhmi::wifiwatch {

// Starts watching when the radio is on and a backup network is set. `config` is the one the screen started with (a change takes a restart).
void start(const PanelConfig& config);

// "" without a backup network; otherwise "main" or "backup": which of the two is asked for now.
const char* using_network();

// The choice of a person ("auto", "main" or "backup", the setting `wifi.prefer`): the watch takes it in its next round (within two seconds), also the one the settings were saved with
// at the start, and asks for the chosen network at once. Anything else is ignored; nothing happens without a backup network.
void set_prefer(const std::string& text);

// The refresh icon was touched: within two seconds, a radio that has no address asks for its network again (the one asked for now, main or backup) and the wait for it starts over; a
// radio that is joined is left alone. The task now also runs on a screen without a backup network, for this.
void rejoin();

}  // namespace armor::solarhmi::wifiwatch
