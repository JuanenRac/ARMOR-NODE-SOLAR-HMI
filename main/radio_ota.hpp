// ARMOR-NODE-SOLAR-HMI - the update of the firmware of the radio chip (ESP32-C6) from the screen, over its SDIO link: only when a person asks for it and confirms it, from the image of
// the microSD card that this build fixed (core/radio_image.hpp, core/radio_update.hpp). The image is read whole into PSRAM and proved before the link is used; the card is not touched
// while it is sent. When the C6 has it set to start, the screen restarts (which resets the C6). Only in the Wi-Fi build; elsewhere start() says "not_available". NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <string>

#include "radio_update.hpp"
#include "web_board.hpp"

namespace armor::solarhmi::radio_ota {

// Adds to what was read of the radio the image of this build, whether it is offered and where an update is.
void fill(web::Radio& radio);

// Starts the update in a task of its own: "" when it started, otherwise why not ("not_available", "busy", "radio_no_image", "no_card", "radio_no_file", "radio_bad_size").
std::string start();

// Where the update is (idle when none ran); may be asked from any task.
radio::Progress progress();

// The screen never waits for the ESP32-C6: a task of its own asks it now and then (board_info::radio_now), and seen() gives the last answer with the update as it is now. Only in
// the Wi-Fi build; elsewhere seen() is a radio of state "none".
void watch();
web::Radio seen();

}  // namespace armor::solarhmi::radio_ota
