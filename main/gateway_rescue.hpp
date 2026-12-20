// ARMOR-NODE-SOLAR-HMI - opens a temporary rescue Wi-Fi network when a fixed address leaves the screen with no gateway, and closes it when the gateway answers again. The rules are
// core/gateway_rescue.hpp's, tested on a computer. Nothing here has run on a board.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <string>

namespace armor::solarhmi::rescue {

struct Config {
  bool enabled = false;       // rescue.on
  bool radio_in_image = false;   // the image has the Wi-Fi radio (the rescue network is an access point of it)
  bool fixed_cable = false;   // the cable has a usable fixed address
  bool fixed_wifi = false;    // the Wi-Fi station has a usable fixed address
  int after_s = 300;          // rescue.seconds
  bool (*update_running)() = nullptr;   // a firmware update is going on over the screen: the network is not closed under it
};

// Starts the watch when the rules say the screen needs it (core/gateway_rescue.hpp, applies). Called once, after the networks were started.
void start(const Config& config);

// "" while the rescue network is closed, otherwise its name and password for the board check page ("NAME / PASSWORD").
std::string status();

}  // namespace armor::solarhmi::rescue
