// ARMOR-NODE-SOLAR-HMI - what the radio last said of the Wi-Fi link (the network, the signal, the channel, the cuts), read every few seconds by a task of its own so that the drawing
// task and the web pages never wait for the radio: they take the figures of the last round. The task also writes a line about the link to the log every half minute. Only in the
// images with Wi-Fi; in the others the figures stay empty. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include "wifi_cover.hpp"

namespace armor::solarhmi::wifistats {

// Starts the sampling when the radio is on.
void start(bool wifi_on, bool heap_check = false);   // heap_check: also walks the whole heap with every memory line (settings: diag.heap)

// A copy of the figures of the last round (empty before the first one).
cover::Wifi now();

}  // namespace armor::solarhmi::wifistats
