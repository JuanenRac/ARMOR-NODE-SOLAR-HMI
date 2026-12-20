// ARMOR-NODE-SOLAR-HMI - the reading of the battery of the screen: the divider on GPIO53 through the converter of the chip (the rules are core/battery_level.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include "battery_level.hpp"
#include "panel_config.hpp"

namespace armor::solarhmi::batt {

// One reading with the settings of now; called every few seconds by the main task. With the option off nothing is read and there is no battery.
void sample(const PanelConfig& config);

// The last reading; present is false while the option is off, the converter cannot be used or there is no battery.
battery::State state();

}  // namespace armor::solarhmi::batt
