// ARMOR-NODE-SOLAR-HMI - the image of the ESP32-C6 that this build of the screen carries and may send (core/radio_update.hpp). Written by tools/pin_radio_image.py from the
// image built from solar_wifi/radio_c6, copied to solar_wifi/radio_c6/prebuilt: do not edit it by hand.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include "radio_update.hpp"

namespace armor::solarhmi::radio {

constexpr Pinned kImage{"3.1.0", 1016880u, "3d110904d20dea2911da2790f1b0e63f8c2d17f498a8dfcf53a3b02c12936496", "radio-c6-3.1.0.bin"};

}  // namespace armor::solarhmi::radio
