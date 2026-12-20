// ARMOR-NODE-SOLAR-HMI - the firmware files of the microSD card, read to prepare an update and never sent: the list of the card, the size, SHA-256 and description of one file, and
// the record kept on the card. This code reaches no network, serial port nor bus. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <string>

#include "fw_prepare.hpp"

namespace armor::solarhmi::fwfiles {

fw::Listing list(const std::string& folder);   // the folders and files of one folder of the card (" the card itself)
void choose(const std::string& name);    // reads that file in a task of its own; ignored while one is being read
fw::Reading reading();                   // where that reading is
bool record(const std::string& line);    // appends the line, with the time, to the record of the card

}  // namespace armor::solarhmi::fwfiles
