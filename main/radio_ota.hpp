// ARMOR-NODE-SOLAR-HMI - the update of the firmware of the radio chip (ESP32-C6) from the screen, over its SDIO link: only when a person asks for it and confirms it, with an image kept on
// the microSD card (folder /armor-radio) and the signed card that names it (core/radio_update.hpp). The screen carries no image of the C6. Nothing is offered unless the signature of the card
// verifies with the key of the A.R.M.O.R. firmware releases and its version is newer than the one the C6 runs; the image is proved again before the link is used. When the C6 has it set to
// start, the screen restarts (which resets the C6). Only in the Wi-Fi build; elsewhere start() says "not_available". NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <string>

#include "radio_update.hpp"
#include "web_board.hpp"

namespace armor::solarhmi::radio_ota {

// Adds to what was read of the radio what the card holds (its version and why it is or is not offered), whether the update is offered and where an update is.
void fill(web::Radio& radio);

// Looks on the microSD card for the card of an update (a small file: nothing else is read) and keeps what it found. Called once when a card is seen, and when a person asks. It takes
// the lock of the card, which the radio shares its controller with, so it is never called while an update runs. Returns at once ("busy") when an update is on its way.
std::string look();

// The same in a task of its own (the one that asked never waits for the card); a look already on its way is not repeated.
void look_later();

// Starts the update in a task of its own: "" when it started, otherwise why not ("not_available", "busy", "radio_no_image" when no signed newer image is on the card).
std::string start();

// Where the update is (idle when none ran); may be asked from any task.
radio::Progress progress();

// The screen never waits for the ESP32-C6: a task of its own asks it now and then (board_info::radio_now), looks at the card when one appears, and seen() gives the last answer with the
// update as it is now. Only in the Wi-Fi build; elsewhere seen() is a radio of state "none".
void watch();
web::Radio seen();

}  // namespace armor::solarhmi::radio_ota
