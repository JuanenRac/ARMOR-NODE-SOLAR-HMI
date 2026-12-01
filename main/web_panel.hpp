// ARMOR-NODE-SOLAR-HMI - the HTTPS server of the web access (core/web_api.hpp says what it answers). Nothing of it exists while the access is off. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <string>

#include "panel_config.hpp"

namespace armor::solarhmi::web {

// Where the memory of TLS comes from. Called once, first thing: with the access off everything stays in the internal memory, as before; with it on the external memory is taken first.
void install_tls_memory(bool access_on);

// Makes the certificate if the board has none yet and starts the server, when the settings switch the access on. The network layer must already be up. False when it is not running.
bool start(const PanelConfig& config);

bool running();
std::string fingerprint();   // SHA-256 of the certificate in hexadecimal, or "" while the server is not running

}  // namespace armor::solarhmi::web
