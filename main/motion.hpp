// ARMOR-NODE-SOLAR-HMI - what moves on the pages: marks along a line of power, the rays of the sun, the light along a battery bar. One timer moves all of them, from the clock and not
// from when the page was drawn, so that a page drawn again with a new answer does not make them jump. Only what is on the page is held; nothing runs while the picture is dark.
// What may move, and how fast, is core/flow_model.hpp.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <cstdint>

#include "flow_model.hpp"
#include "lvgl.h"

namespace armor::solarhmi::motion {

struct Spot {
  int x, y;
};

// The setting "animations": off, everything stands still (the direction of a line is then told by an arrow that does not move).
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
// A light that runs along the filled part (0 to 100 %) of a bar while the battery takes (forward) or gives (backward) power.
void shimmer(lv_obj_t* parent, int x, int y, int w, int h, double percent, const flow::Flow& power);

}  // namespace armor::solarhmi::motion
