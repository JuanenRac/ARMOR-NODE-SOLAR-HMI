// ARMOR-NODE-SOLAR-HMI - the reading link of the screen to ARMOR-SERVER, in a task of its own: it signs in with the panel account (core/panel_session.hpp) and reads the solar equipment
// every few seconds (core/server_link.hpp). It only starts when the option "link" is on and the server is set up; it writes only the order to a battery a person typed, while the switch of the screen is on, and the orders of the battery service mode the screen kept. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

#include <vector>

#include "battery_order.hpp"
#include "manual_retry.hpp"
#include "notice_silence.hpp"
#include "order_log.hpp"
#include "panel_config.hpp"
#include "server_link.hpp"
#include "service_delivery.hpp"
#include "server_update.hpp"
#include "solar_data.hpp"
#include "solar_view.hpp"
#include "voice_link.hpp"

namespace armor::solarhmi::net {

struct View {
  Snapshot snapshot;
  Notices notices;                // the battery notices of the server, read with the same turn (core/notices_data.hpp)
  Link link = Link::kNever;
  std::uint32_t generation = 0;   // goes up with every answer
  bool orders_enabled = false, orders_may = false, orders_no_pin = false;   // `battery_ops` of the last list, given with every view
  bool snapshot_kept = false;     // the caller said it already has this generation: `snapshot` is left empty (nothing is copied)
};

bool start(const PanelConfig& config, bool (*online)());   // `online`: an interface has an address
// Whether this start is a demonstration (setting `demo`): view() and history_reply() then give the made-up installation of core/demo_plant.hpp, nothing is read from a server and no
// order can be sent.
bool demo();
// The history of one stack for the page of charts: asking sets what the link task reads after its next turn (only the last ask counts), and the reply says what came. A caller that
// already holds `known_generation` is not given the history again.
void ask_history(const std::string& node, const std::string& device, int minutes);
HistoryReply history_reply(std::uint32_t known_generation = UINT32_MAX);
// The history of the cells of one battery (module) of a stack for the page of the cell charts: the same way, over the same session.
void ask_cell_history(const std::string& node, const std::string& device, int module, int minutes);
CellHistoryReply cell_history_reply(std::uint32_t known_generation = UINT32_MAX);
// The energy of the inverters counted by the server (the page of the energy): the same way; `range` is an index of energy_ranges().
void ask_energy(int range);
EnergyReply energy_reply(std::uint32_t known_generation = UINT32_MAX);
// The installation of the energy accounting (read only), read when the page asks for it.
void ask_topology();
TopologyReply topology_reply(std::uint32_t known_generation = UINT32_MAX);
// One spoken order (core/voice_link.hpp): `voice_recording` when the microphone starts, `voice_send` with what it recorded (16 kHz, one channel), and `voice_turn` says where it stands.
// The recording is sent once, to the house address only, and is not kept.
bool voice_recording();
void voice_send(std::vector<std::int16_t> samples, const std::string& language, const std::string& grammar_header);
voice::Turn voice_turn();
void voice_dismiss();
// Silencing a battery notice (core/notice_silence.hpp): the switch of the screen is `allow_silence`; the order is sent once by the link task, to the house address only.
void allow_silence(bool allowed);
bool silence_start(const std::string& id, bool silenced, const std::string& pin);
silence::View silence_view();
void silence_dismiss();
View view(std::uint32_t known_generation = UINT32_MAX);   // a caller that already holds `known_generation` is not given the data again
// The order to a battery (core/battery_order.hpp). The two steps are queued here and sent by the link task; both answer false when nothing can be sent (the link is not running, the
// switch is off, one is on its way or a value is wrong). `allow_orders` is the switch of the screen, asked again before each step leaves.
void allow_orders(bool allowed);
bool order_start(const std::string& node, int port, const std::string& serial, const std::string& pin, const std::string& op);   // op: order::kOperation (reset the counters) or order::kClearFaults
bool order_execute(const std::string& serial, const std::string& pin);
void order_dismiss();
order::View order_view();
// The orders of the battery service mode the screen keeps (core/service_delivery.hpp). The screen offers the oldest one every turn; the link task sends it, from the house or the VPN only. True when
// it has been dealt with (taken by the server, or let go after being refused for minutes) and can leave the outbox.
service_delivery::Handover service_deliver(const std::string& order, bool needs_admin);
// The name and PIN of an administrator for the orders that need one (kept in memory only), and how that stands.
void service_approve(const std::string& user, const std::string& pin);
service_delivery::ApprovalState service_approval();
// The history of the orders that ended (core/order_log.hpp), kept in flash: loaded once at the start, newest first. Every order that ends is in it, with how it ended and why; no PIN.
void order_history_load();
std::vector<order::LogEntry> order_history();
// Asks the server (with the account of the wall panel, the house address first) for a newer firmware of the screen for this `board` than `running`. With `take`, and something newer,
// the image is downloaded and handed to it. Blocks; called from a task of its own. "" when it went well (an empty offer: nothing newer), otherwise a short reason.
using Read = std::function<int(char* buffer, std::size_t size)>;
using Take = std::function<std::string(std::size_t size, const std::string& signature, const Read& read)>;
std::string server_firmware(const PanelConfig& config, const std::string& board, const std::string& running, serverupdate::Offer& offer, const Take& take = nullptr);
// "off", or what the last turn ended with, for the console.
const char* last_result();
// How long ago the server last answered a whole turn, in seconds (-1: never), and how many turns in a row got no answer (0 while it answers): the figures of the Wi-Fi diagnostics.
std::int64_t answer_age_s();
unsigned failed_turns();
// The refresh icon (core/manual_retry.hpp): asks the link for a turn now, without the growing pause between turns, and starts counting the failed turns again. False when the link is not
// running (no server set up, or a demonstration) or a try is already under way. `retry_phase` says how the try stands: under way, answered, or not answered (shown for a few seconds).
bool retry_now();
retry::Phase retry_phase();
// The network has just got its address: asks for a turn now and starts the pause again from its short start, without showing anything on the refresh icon. Does nothing while the link is not running.
void wake();

}  // namespace armor::solarhmi::net
