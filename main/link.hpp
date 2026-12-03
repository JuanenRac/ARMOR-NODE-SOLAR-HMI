// ARMOR-NODE-SOLAR-HMI - the reading link of the screen to ARMOR-SERVER, in a task of its own: it signs in with the panel account (core/panel_session.hpp) and reads the solar equipment
// every few seconds (core/server_link.hpp). It only starts when the option "link" is on and the server is set up; it writes nothing to the server. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <cstdint>
#include <string>

#include "panel_config.hpp"
#include "server_link.hpp"
#include "solar_data.hpp"
#include "solar_view.hpp"

namespace armor::solarhmi::net {

struct View {
  Snapshot snapshot;
  Link link = Link::kNever;
  std::uint32_t generation = 0;   // goes up with every answer
  bool snapshot_kept = false;     // the caller said it already has this generation: `snapshot` is left empty (nothing is copied)
};

bool start(const PanelConfig& config, bool (*online)());   // `online`: an interface has an address
// The history of one stack for the page of charts: asking sets what the link task reads after its next turn (only the last ask counts), and the reply says what came. A caller that
// already holds `known_generation` is not given the history again.
void ask_history(const std::string& node, const std::string& device, int minutes);
HistoryReply history_reply(std::uint32_t known_generation = UINT32_MAX);
View view(std::uint32_t known_generation = UINT32_MAX);   // a caller that already holds `known_generation` is not given the data again
// "off", or what the last turn ended with, for the console.
const char* last_result();

}  // namespace armor::solarhmi::net
