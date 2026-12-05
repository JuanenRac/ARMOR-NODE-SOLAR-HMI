// ARMOR-NODE-SOLAR-HMI - the HTTPS server of the web access (core/web_api.hpp says what it answers). Nothing of it exists while the access is off. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <functional>
#include <string>

#include "ota.hpp"
#include "panel_config.hpp"
#include "web_api.hpp"
#include "web_backup.hpp"
#include "web_board.hpp"
#include "web_config.hpp"
#include "web_data.hpp"
#include "web_firmware.hpp"

namespace armor::solarhmi::web {

// Where the memory of TLS comes from (the link to the server, the look at GitHub, an update, the web access): the external memory first, the internal one only when that cannot give it.
// Called once, first thing.
void install_tls_memory();
// How many TLS blocks had to come from the internal memory since the start.
unsigned tls_internal_blocks();

// How the server asks the rest of the firmware for what the pages show. Both are called from the server's task.
struct Sources {
  std::function<PanelConfig()> settings;   // the stored settings (its secrets are never written to a page: core/web_data.hpp)
  std::function<BoardFacts()> facts;
  std::function<Change(const std::string& body, std::uint32_t source)> change;   // checks, saves and takes a change of the settings
  std::function<bool()> install;     // starts the install of the newer release; false when there is none
  std::function<Board()> board;      // the chips, memory, network and slots, as read now
  std::function<bool()> forget;      // erases the settings, the PIN, the web account and the certificate
  std::function<bool()> check;       // looks at GitHub now; false while a look or an install is under way
  std::function<std::string(std::size_t length, const std::string& signature, const ota::Receive& receive)> upload;   // installs an image the browser sends: "" or why not
  std::function<std::string()> slot_switch;   // proves the other slot and sets it to start: "" or why not (the restart is asked by the caller)
  std::function<std::string()> slot_copy;     // starts the copy of the running image into the other slot: "" or why not
  std::function<std::string()> backup_list;   // the settings files of the card, as JSON
  std::function<BackupAnswer(const std::string& body, std::uint32_t source, bool secure)> backup;
  std::function<std::string(const std::string& uri, std::string_view language)> history;    // the charts of one equipment, as JSON
  std::function<std::string(std::string_view language)> firmware;                          // preparing an update from the card: nothing is sent
  std::function<FirmwareAnswer(const std::string& body)> firmware_order;                   // chooses a file or writes the record
  std::function<void()> restart;     // asks for a restart, made after the answer has left
};

// Called every second by the main task: starts, stops or starts again the servers as the settings of now ask, so that the switch of the screen works without a restart. The HTTPS
// server needs a certificate (made the first time, on the stack of the caller) and more internal memory than the HTTP one: state() tells what could not start.
void service(const PanelConfig& config, const Sources& sources, bool network);
State state();

// The one account of the web access. It is read from flash by load_account and can only be written from the board (screen or console); a change ends every session.
void load_account();
std::string account_name();                                            // "" while there is none
bool set_account(const std::string& name, const std::string& password);   // false: the name or the password cannot be used, or it could not be saved
bool forget_account();

bool running();
std::string fingerprint();   // SHA-256 of the certificate in hexadecimal, or "" while the server is not running

}  // namespace armor::solarhmi::web
