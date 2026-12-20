// ARMOR-NODE-SOLAR-HMI - the view that reads the QR of a battery label with the front camera (LVGL 9, 1024 x 600): the picture of the camera turned left to right (it looks at the
// person), the lines to aim, the time left, what the last code was, and Cancel. A label of a battery the screen shows closes the view and opens the page of that battery.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// It touches no board: the camera comes as functions (main/camera.cpp on the board, a made-up one in the screen simulator), and what a code means is core/scan_model.hpp.
// The camera is asked to stop, and the memory of the view is given back, whenever the view is left. NOT VERIFIED ON A BOARD.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "solar_data.hpp"

namespace armor::solarhmi::scan_ui {

struct Context {
  std::function<bool()> start;          // turns the camera on (it starts in a task of its own); false: it cannot start now
  std::function<void()> stop;           // turns it off and frees what it holds; it may finish a moment later in its own task
  std::function<std::string()> state;   // "starting", "running", "off" or "failed:<why>"
  // The newest picture (grey, 8 bits a point, already turned left to right) when its number is not `known`; `known` becomes its number.
  std::function<bool(std::uint32_t& known, std::uint8_t* grey, int width, int height)> picture;
  std::function<bool(std::string& text)> text;            // a text the decoder read, each one once
  std::function<std::vector<Battery>()> batteries;        // the batteries the screen shows now
  std::function<void(std::size_t battery, int module)> found;   // a battery of the screen was read: called once the view is closed
  std::function<void()> closed;         // left without a battery (Cancel)
  bool simulated = false;               // a made-up camera (the screen simulator): the view says so
  // For a view that reads any code of the family (the service mode reads a battery label and a slot sticker): each text the decoder reads goes to `accept`, which returns "" when it
  // took it (the view closes and `accepted` is called) or the words to show under the picture while the view keeps looking. Absent: the view looks for a battery of the screen.
  std::function<std::string(const std::string& text)> accept;
  std::function<void()> accepted;
  std::string title;                    // the heading, already in the language of the screen; empty: the usual one
};

// Builds the view, makes it the one shown and turns the camera on. `language` is one of the eight.
void show(Context context, const std::string& language);
// Turns the camera off, shows again the screen there was before and frees the view. Not to be called from one of its own events.
void close();
// Which step is shown ("starting", "looking", "found", "timed_out", "failed", "closed"), and the touch on "Scan again" for the screen simulator.
const char* stage_name();
void again_now();

}  // namespace armor::solarhmi::scan_ui
