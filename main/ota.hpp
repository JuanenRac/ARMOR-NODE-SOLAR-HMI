// ARMOR-NODE-SOLAR-HMI - an update over the network, asked from the serial console while the option "update" is on: the image goes to the other application slot and is set to start only if
// core/update_policy.hpp accepts it (signed with the key of the A.R.M.O.R. releases, for this board, newer than the one that runs). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include "update_progress.hpp"
#include "web_board.hpp"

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

// Reads, once at the start, the breadcrumb that an install left in the kept memory: when the run before ended inside an install (a restart without power loss) the last step and byte are
// written to the log and kept for install_trace(). Call it early at the start, before any install.
void report_install_trace();
// "" or, after an install that ended in a restart, where it was ("update stopped at step write, 1310720 bytes, block 320, ..."): for the About page and the web status.
std::string install_trace();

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

// The two application slots as they are now, with what the boot loader says of each.
std::vector<web::Slot> slots();
// Proves what the other slot holds (core/slot_trust.hpp) and, only then, sets it to start at the next restart: "" or why not. Reads the whole slot, about a second.
std::string switch_slot();
// Starts, in a task of its own, a copy of the running image into the other slot: "" or why not. progress() says where it is; copy_result() how the last one ended.
std::string start_copy();
std::string copy_result();   // "" none yet, "copying", "done" or the reason it failed

}  // namespace armor::solarhmi::ota
