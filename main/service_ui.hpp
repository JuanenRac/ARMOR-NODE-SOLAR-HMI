// ARMOR-NODE-SOLAR-HMI - the battery service mode on the glass (LVGL 9, 1024 x 600): the open sessions and the groups, the opening of a session, and the assistant that guides a
// session step by step (the group off, the battery out or in, the cables, the group on), shows what the group says afterwards, asks when it differs from what was expected and reads the
// stickers (the battery's and the slot's) with the camera. All the decisions are core/service_session.hpp; this file only draws, touches and keeps the book while the screen is on.
// It gives no order to any battery and does not need the server: everything it does is kept in an outbox for a server that takes it later. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "service_delivery.hpp"
#include "service_session.hpp"
#include "solar_data.hpp"

namespace armor::solarhmi::service_ui {

struct Context {
  std::function<std::vector<Battery>()> batteries;      // the batteries the screen shows now
  std::function<std::int64_t()> now_ms;                 // a monotonic clock in milliseconds (it does not move when the wall clock is set)
  std::function<std::int64_t()> wall_ms;                // the wall clock in milliseconds since 1970, 0 while it is not set
  std::function<service::Settings()> settings;          // the switch (service.local) and the figures of the settings file
  std::function<bool()> admin;                          // the PIN session is open
  std::function<std::string()> load;                    // what was saved last ("" for nothing)
  std::function<bool(const std::string&)> save;         // keeps the book across a restart; false when it could not
  std::function<std::uint64_t()> entropy;               // something unpredictable for the id of a session
  std::function<bool()> linked;                         // the screen is linked to the server
  std::function<service_delivery::Handover(const std::string&, bool needs_admin)> deliver;      // hands the oldest kept order to the server; says whether it leaves the outbox
  std::function<void(const std::string& user, const std::string& pin)> approve;   // the typed name and PIN of an administrator
  std::function<service_delivery::ApprovalState()> approval;
  // the camera, as the scan view takes it; without camera_start the stickers cannot be read and the lists are used
  std::function<bool()> camera_start;
  std::function<void()> camera_stop;
  std::function<std::string()> camera_state;
  std::function<bool(std::uint32_t& known, std::uint8_t* grey, int width, int height)> camera_picture;
  std::function<bool(std::string& text)> camera_text;
  bool camera_simulated = false;
  std::function<void(const std::string& line)> reminder;   // a session went past its time: the screen says so (every hour, on the screen only, never as an alert)
};

// Keeps the hooks, loads the saved book and starts the clock of the sessions (a timer of one second that looks at the groups, closes what the verification closes, saves and
// reminds). Called once when the screen starts; nothing happens until the switch is on.
void init(Context context);
// Opens the assistant; `banner` is a line shown on top (the reminder). `language` is one of the eight.
void show(const std::string& language, const std::string& banner = std::string());
void close();
bool is_open();
// Whether the screen may give an order to a battery of this group (or change its port settings): not while a session is open there.
bool blocked(const std::string& node, const std::string& device);
// The pages and the touches, for the screen simulator: page ("closed", "home", "start", "session"), and a touch by name ("group:node:device", "case:short", "minutes:60",
// "slot:3", "begin", "session:node:device", "next", "rewired", "answer:keep_waiting" ..., "cancel", "done", "back", and "admin", "admin:name", "admin:pin", "admin:send" for the administrator's page);
// false when there is no such touch on the page shown.
const char* page_name();
bool press(const std::string& touch);
// One second of the engine (the same the timer runs), for the simulator and its fake clock.
void step_now();
const service::Machine& machine();

}  // namespace armor::solarhmi::service_ui
