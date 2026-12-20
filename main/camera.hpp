// ARMOR-NODE-SOLAR-HMI - the front camera of the Guition JC1060P470C (OV02C10 on MIPI-CSI, its SCCB on the I2C bus of the touch panel), used only to read the QR of a battery label.
// At the start the sensor is only asked who it is; the camera is on only while the scan view is open, in a task of its own that makes a grey picture of each frame, gives the
// view a preview and decodes the QR codes in it (quirc). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstdint>
#include <string>

#include "driver/i2c_master.h"

namespace armor::solarhmi::camera {

// Asks the sensor on `bus` for its id (nothing else is sent). True when an OV02C10 answered; the board check and the log get the line of description() either way.
bool probe(i2c_master_bus_handle_t bus);
// What the board check shows: the sensor and its mode, or why there is none, and how the last start of the camera ended when it failed.
std::string description();
// Starts the camera in its task; false when it cannot start now (no sensor, or the last start is still ending).
bool start();
// Asks the task to stop: it turns the sensor and the receiver off and gives back every buffer, then ends. Returns at once.
void stop();
// "off", "starting", "running" or "failed:<why>".
std::string state();
// The newest preview (grey, turned left to right) when its number is not `known`; and each text read, once.
bool picture(std::uint32_t& known, std::uint8_t* grey, int width, int height);
bool text(std::string& out);

}  // namespace armor::solarhmi::camera
