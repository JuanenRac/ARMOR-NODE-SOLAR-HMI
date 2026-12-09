// ARMOR-NODE-SOLAR-HMI - what the screen writes to and takes from the microSD card for itself: its settings and its log exported to a folder of the card, and an update of
// the screen from an image kept on the card (with the same signature, board and version checks as an update from GitHub or from a browser). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <string>

#include "panel_config.hpp"

namespace armor::solarhmi::sdtools {

constexpr const char* kExportFolder = "/armor-export";

// Writes the settings (without any password: core/config_backup.hpp) and the log kept in memory to a new folder inside /armor-export. "" when written, with the
// folder in `folder`; otherwise a short reason: "no_card", "busy", "mkdir", "write".
std::string export_to_card(const PanelConfig& config, std::string& folder);

// Whether `path` names an image of the screen that can be installed from the card: a ".bin" with its signature "<path>.sig2" next to it.
bool installable(const std::string& path);

// Starts the install of the image at `path` in a task of its own and restarts the screen when it is set to start. "" when started; otherwise a short reason.
// The progress is the one of every install (ota::progress()); the end is told by install_result().
std::string install_from_card(const std::string& path);

// "" none yet, "installing", "done" (the screen restarts) or the reason it failed.
std::string install_result();

}  // namespace armor::solarhmi::sdtools
