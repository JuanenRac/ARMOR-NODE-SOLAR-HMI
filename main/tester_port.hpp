// ARMOR-NODE-SOLAR-HMI - the ports of the board for the battery and inverter checker: the RS485 of the board and, with the adapter board, RS232, a TTL UART and CAN.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// NOT VERIFIED ON A BOARD. The pins are settings of the build (main/Kconfig.projbuild); the RS485 of the board is GPIO26 and GPIO27 with an automatic direction chip, so there is no
// direction pin to drive. Without the adapter board (CONFIG_SOLAR_TESTER_ADAPTER off) only the RS485 opens; the others answer "port not available". CAN is never written to.
#pragma once
#include "tester_session.hpp"

namespace armor::solarhmi::tester {

// The line of the board. One port is open at a time; open() closes the one that was.
Line& board_line();

}  // namespace armor::solarhmi::tester
