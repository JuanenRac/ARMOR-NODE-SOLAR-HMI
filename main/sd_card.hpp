// ARMOR-NODE-SOLAR-HMI - the microSD card of the board (setting `sdcard`, off by default): SDMMC slot 0 (CLK 43, CMD 44, D0-D3 39-42), its pins powered by the internal LDO channel 4.
// The slot has no card-detect pin, so the card is asked every few seconds and let go when it stops answering. The radio chip is on slot 1 of the same controller: the card is only
// touched after the radio has started, and only its own slot is ever released. Nothing on the card is run. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <cstdint>
#include <mutex>

namespace armor::solarhmi::sd {

constexpr const char* kRoot = "/sdcard";

enum class State { kOff, kNoCard, kReady };

struct Status {
  State state = State::kOff;
  std::uint64_t total = 0, free = 0;   // bytes; 0 while there is no card
};

// Starts the task that follows the setting: `wanted` is asked every turn. Call it once, after the radio.
void start(bool (*wanted)());
Status status();
// Held while files are read or written, so that the card is not unmounted under them.
std::unique_lock<std::mutex> lock();
bool ready();           // only meaningful while lock() is held
void refresh_space();   // after a change of the files; with lock() held

}  // namespace armor::solarhmi::sd
