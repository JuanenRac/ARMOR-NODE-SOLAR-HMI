// ARMOR-NODE-SOLAR-HMI - the HTTPS server of the web access (core/web_api.hpp says what it answers). Nothing of it exists while the access is off. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <cstdint>
#include <functional>
#include <string>

#include "panel_config.hpp"
#include "web_data.hpp"
#include "web_edit.hpp"

namespace armor::solarhmi::web {

// Where the memory of TLS comes from. Called once, first thing: with the access off everything stays in the internal memory, as before; with it on the external memory is taken first.
void install_tls_memory(bool access_on);

// How the server asks the rest of the firmware for what the pages show, and tells it what a person asked. All are called from the server's task.
struct Sources {
  std::function<PanelConfig()> settings;   // the stored settings (its secrets are never written to a page: core/web_data.hpp)
  std::function<BoardFacts()> facts;
  std::function<EditAnswer(const std::string& body, std::uint32_t source)> change;   // checks, applies and stores a change of settings
  std::function<bool()> install_update;                                               // false: there is nothing to install, or it is under way
  std::function<void()> restart;
};

// Makes the certificate if the board has none yet and starts the server, when the settings switch the access on. The network layer must already be up. False when it is not running.
bool start(const PanelConfig& config, Sources sources);

// The one account of the web access. It is read from flash by load_account and can only be written from the board (screen or console); a change ends every session.
void load_account();
std::string account_name();                                            // "" while there is none
bool set_account(const std::string& name, const std::string& password);   // false: the name or the password cannot be used, or it could not be saved
bool forget_account();

bool running();
std::string fingerprint();   // SHA-256 of the certificate in hexadecimal, or "" while the server is not running

}  // namespace armor::solarhmi::web
