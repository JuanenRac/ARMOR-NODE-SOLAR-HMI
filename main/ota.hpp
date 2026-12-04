// ARMOR-NODE-SOLAR-HMI - an update over the network, asked from the serial console while the option "update" is on: the image goes to the other application slot and is set to start only if
// core/update_policy.hpp accepts it (signed with the key of the A.R.M.O.R. releases, for this board, newer than the one that runs). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <functional>
#include <string>

#include "update_progress.hpp"

namespace armor::solarhmi::ota {

// True when the internal memory is below what a TLS connection needs (core/release_check.hpp: memory_low). May be asked from any task.
bool memory_low();

// Waits, up to kMemoryWaits times kMemoryWaitMs, for the internal memory to come back above that line; true when it is. It never refuses to go on: a connection that is made anyway may
// well work, and if it does not, the reason says "low memory".
bool wait_for_memory();

// Blocks for as long as the download takes. "" when the new image is set to start at the next restart; otherwise a short reason.
std::string install(const std::string& url);

// Gives the next piece of an image that a browser sends: the bytes written to `buffer` (more than 0), 0 to be asked again, or less than 0 when no more will come (kCut: the connection
// ended; kSlow: it sends too little to be waited for).
constexpr int kCut = -1;
constexpr int kSlow = -2;
using Receive = std::function<int(char* buffer, std::size_t size)>;

// Installs an image of `length` bytes sent by a browser, with the signature of its manifest (the text of `<image>.sig2`). The same slot, watch and checks as a download: the signature,
// this program, this board and a newer version; nothing is set to start unless all of them pass. "" when it will start at the next restart; otherwise a short reason.
std::string install_upload(std::size_t length, const std::string& signature, const Receive& receive);

// How far the install that is under way has gone (idle when none is). May be asked from any task: the screen draws it from its own.
update_progress::Progress progress();

// True once after a start that followed an install given up by the watch (core/update_progress.hpp).
bool last_install_stalled();

// The name of the build that runs (core/update_policy.hpp: board_name), as the images of a release are named: "jc1060-rev3-newpanel-wifi".
std::string board();

// Says in the log, at the start, that the image that runs is on probation, or that an update before it was not confirmed.
void report_probation();

// Decides about an image installed over the network and not confirmed yet (core/update_confirm.hpp): it is confirmed once the screen is up and, when a network is set up, it has an
// address; without that for CONFIG_SOLAR_OTA_CONFIRM_DEADLINE_S seconds the chip goes back to the previous image. True when nothing is left to decide. Does nothing for a normal start,
// an image written by cable or a confirmed one.
bool settle_probation(bool screen_up, bool needs_address, bool has_address);

}  // namespace armor::solarhmi::ota
