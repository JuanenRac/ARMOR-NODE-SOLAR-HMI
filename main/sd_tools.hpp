// ARMOR-NODE-SOLAR-HMI - what the screen writes to and takes from the microSD card for itself: its settings and its log exported to a folder of the card, those settings read back
// (core/config_import.hpp), and an update of the screen from an image kept on the card (with the same signature, board and version checks as an update from GitHub or from a browser).
// NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "hmac_sha256.hpp"
#include "panel_config.hpp"

namespace armor::solarhmi::sdtools {

constexpr const char* kExportFolder = "/armor-export";

// Writes the settings and the log kept in memory to a new folder inside /armor-export. Without a passphrase (empty) the settings hold no password; with one the passwords go in
// too, only encrypted, and only while `config.export_passwords` is on (core/config_backup.hpp). "" when written, with the folder in `folder`; otherwise a short reason:
// "secrets_off", "short_passphrase", "no_card", "busy", "mkdir", "write".
std::string export_to_card(const PanelConfig& config, std::string_view passphrase, std::string& folder);

// The folders of /armor-export that hold a settings file, the newest first (core/config_import.hpp). Read once per call, only when a person asks: a card that is not mounted is
// looked for once (sd::ask) and "no_card" is answered; the person asks again later. "" when read.
std::string list_exports(std::vector<std::string>& folders);

// The text of /armor-export/<folder>/settings.json, at most the size of a settings file. "" when read; otherwise "no_card", "bad_name", "no_file" or "too_large".
std::string read_export(const std::string& folder, std::string& text);

// PBKDF2-HMAC-SHA256 of a passphrase with the SHA of the chip (backup::Derive), the same result as the one of core/pin_gate.hpp. The task that calls it runs at the lowest
// priority meanwhile, so that the many rounds never hold the other tasks nor the idle ones the watchdog follows.
hash::Digest derive_key(std::string_view passphrase, const std::uint8_t* salt, std::size_t salt_size, std::uint32_t iterations);

// Whether `path` names an image of the screen that can be installed from the card: a ".bin" with its signature "<path>.sig2" next to it.
bool installable(const std::string& path);

constexpr const char* kImageFolder = "/armor-update";
constexpr std::size_t kMaxImages = 6;

// The images of the screen kept on the card (".bin" with its signature) in /armor-update and in the top folder, at most kMaxImages. "" when the card was read. Whether one of them may be
// installed (signature, program, board, version) is told by the install itself.
std::string list_images(std::vector<std::string>& paths);

// Every file and folder of `folder` ("" the card itself), folders first, at most kMaxShown; `more` says that there were others. "" when read.
struct Entry {
  std::string name;
  bool folder = false;
};
constexpr std::size_t kMaxShown = 60;
std::string list_entries(const std::string& folder, std::vector<Entry>& entries, bool& more);

// Deletes the file or folder at `path`, with everything inside, holding the card (core/sd_remove.hpp). "" when gone; otherwise a short reason. For a task that may wait.
std::string remove_now(const std::string& path);
// The same in a task of its own, for the screen. "" when started; `remove_result` is "removing", then "done" or the reason it failed.
std::string remove_begin(const std::string& path);
std::string remove_result();

// Starts the install of the image at `path` in a task of its own and restarts the screen when it is set to start. "" when started; otherwise a short reason.
// The progress is the one of every install (ota::progress()); the end is told by install_result().
std::string install_from_card(const std::string& path);

// "" none yet, "installing", "done" (the screen restarts) or the reason it failed.
std::string install_result();

}  // namespace armor::solarhmi::sdtools
