// ARMOR-NODE-SOLAR-HMI - the screen of the battery and inverter checker: the warning, the choice of port and protocol, the reading, the verdict and the report. READ ONLY.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// It touches no board: the port is a `tester::Line` (the board's, or a simulated one in the screen simulator), the clock and the place where a report is kept are given, so the simulator
// draws it too. NOT VERIFIED ON A BOARD.
#pragma once
#include <cstdint>
#include <functional>
#include <string>

#include "tester_eval.hpp"
#include "tester_session.hpp"

namespace armor::solarhmi::tester_ui {

struct Context {
  tester::Line* line = nullptr;
  std::function<std::uint64_t()> now_ms;                   // milliseconds from any fixed start
  std::function<std::string()> clock;                      // "2026-12-03 10:21" or "" while the clock has not been set
  std::function<tester::Thresholds()> thresholds;          // the thresholds file, read when a check ends
  // Keeps the last report of a kind ("battery" or "inverter"); false when it could not be kept. Absent: the screen offers no saving.
  std::function<bool(const std::string& kind, const std::string& text, const std::string& json)> save;
  std::function<void()> closed;                            // the screen is left (the previous one is shown again by itself)
  // The last make, model, protocol, port and speed chosen for a kind ("battery" or "inverter"), as one text. Absent: nothing is remembered.
  std::function<std::string(const std::string& kind)> load_choice;
  std::function<void(const std::string& kind, const std::string& value)> save_choice;
  bool adapter = false;                                    // the adapter board (RS232, TTL UART, CAN) is fitted: without it those protocols are shown greyed
  bool can_ack = false;                                    // the CAN controller acknowledges what it hears (setting can.ack); nothing is sent
  bool simulated = false;                                  // the port is a simulated one (the screen simulator): the screen says so
  bool demo = false;                                       // the demonstration mode: whatever is chosen, one made-up unit of the kind answers (the line must be a simulated one)
};

// Shows the checker (the warning first) and runs it: the one of batteries and BMS, or the one of inverters. `language` is one of the eight. The screen is built now and destroyed (with
// everything it holds) when it is left.
void show(Context context, const std::string& language, tester::Kind kind);
// Stops any reading, closes the port and shows again the screen there was before. Not to be called from one of its own events.
void close();
// Which stage is shown ("warning", "setup", "running", "result", "failed", "report"), and the two touches a test or the screen simulator makes without a finger: the one that arms the
// checker after the warning and the one that starts a check with the protocol of the given key.
const char* stage_name();
void arm_now();
bool start_now(const std::string& protocol_key, int modbus_address);
// The touches of the lists for the screen simulator: chooses the first model of a make, and opens one list (0 make, 1 model, 2 protocol, 3 port, 4 speed).
void pick_brand(const std::string& brand);
void open_list(int row);

}  // namespace armor::solarhmi::tester_ui
