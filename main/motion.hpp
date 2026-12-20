// ARMOR-NODE-SOLAR-HMI - what moves on the pages: marks along a line of power, the rays of the sun, the bars and icons of the batteries. One timer moves all of them, from the clock and
// not from when the page was drawn, so that a page drawn again with a new answer does not make them jump. Only what is on the page is held, only what is on the glass is moved, and
// nothing runs while the picture is dark. What may move, and how fast, is core/flow_model.hpp.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstdint>

#include "flow_model.hpp"
#include "lvgl.h"

namespace armor::solarhmi::motion {

constexpr std::uint32_t kChargeColour = 0x22C55E, kDischargeColour = 0xFF7A1A;

struct Spot {
  int x, y;
};

// The setting "animations": off, everything stands still (a direction is then told by arrows that do not move).
void enable(bool on);
bool enabled();
// Forgets what was moving; to be called before the page that holds it is cleaned or deleted.
void reset();
// Nothing is moved while paused (the picture is dark).
void pause(bool paused);

// A line of power through `count` points (2 to 4), forward from the first to the last.
void line(lv_obj_t* parent, const Spot* points, int count, const flow::Flow& power, std::uint32_t colour);
// The sun in a square of `size` at (x, y): its rays turn only while the panels give power.
void sun(lv_obj_t* parent, int x, int y, int size, std::uint32_t colour, bool producing);

// The bar of the state of charge, 0 to 100. Charging (forward): green, marks that go right and a piece that grows ahead of the charge. Discharging (backward): orange, marks that go
// left and the end of the charge that drains away. At rest, or without a fresh figure: `idle_colour`, still. `percent` below zero: not known, an empty bar.
void bar(lv_obj_t* parent, int x, int y, int w, int h, double percent, const flow::Flow& power, std::uint32_t idle_colour);
// The symbol of a battery (a label) fills up step by step while charging and empties while discharging; at rest it keeps its text.
void battery_icon(lv_obj_t* label, const flow::Flow& power);
// A soft light behind a mark of state, breathing once every `period_ms`; with the animations off, or `period_ms` 0, there is none.
void halo(lv_obj_t* parent, int centre_x, int centre_y, int size, std::uint32_t colour, std::uint32_t period_ms);
// A thermometer 12 x 40 whose column is as high as the temperature says (-10 to 70); its bulb breathes slowly, faster when it is out of its limits.
void thermometer(lv_obj_t* parent, int x, int y, double celsius, std::uint32_t colour, bool alarmed, bool fresh);
// Two dots that go round each other: the BMS is balancing cells.
void balancing(lv_obj_t* parent, int x, int y, std::uint32_t colour, bool fresh);

}  // namespace armor::solarhmi::motion
