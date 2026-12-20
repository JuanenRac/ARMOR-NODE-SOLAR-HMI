// ARMOR-NODE-SOLAR-HMI - what the checker keeps in flash: the thresholds file (checker.json) and the last report of each kind. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Both live in the settings partition under their own namespace ("checker"), as text. The thresholds file is written with the defaults the first time it is asked for, so that it can be
// read, edited and put back (by the serial console or the web access); a file that does not pass core/tester_eval.hpp's load_thresholds is told to the person and the defaults are used.
#pragma once
#include <string>

#include "tester_eval.hpp"

namespace armor::solarhmi::tester::store {

// The thresholds file as text; "" when there is none yet.
std::string load_thresholds_text();
bool save_thresholds_text(const std::string& text);

// The thresholds to use: the file when it is there and valid, else the defaults (and `problems` says what was refused).
Thresholds load_thresholds(std::vector<std::string>* problems);

// The last report of a kind ("battery" or "inverter"), as text for people and as JSON; saving replaces the previous one.
bool save_report(const std::string& kind, const std::string& text, const std::string& json);
std::string load_report_text(const std::string& kind);
std::string load_report_json(const std::string& kind);

// The last choice of the lists of a kind, as one text; saving an unchanged one writes nothing.
std::string load_choice(const std::string& kind);
void save_choice(const std::string& kind, const std::string& value);

}  // namespace armor::solarhmi::tester::store
