// ARMOR-NODE-SOLAR-HMI - a download from the microSD card in pieces: the card is held to read a piece and let go while the piece travels, so that a long download does not keep the screen waiting.
// While one is under way the file stays open, so the card is not unmounted and nothing is deleted or renamed. Pure: tested on a computer (tests/test_sd_plan.cpp).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <atomic>
#include <cstddef>

namespace armor::solarhmi::sdstream {

// The downloads under way.
class Users {
 public:
  void enter() { count_.fetch_add(1); }
  void leave() { count_.fetch_sub(1); }
  bool any() const { return count_.load() > 0; }

 private:
  std::atomic<int> count_{0};
};

// `lock()` gives a holder of the card, `read()` the bytes of the next piece (fewer than `size` at the end), `send(got)` false when the other side went away.
template <class Lock, class Read, class Send>
bool pieces(std::size_t size, Lock lock, Read read, Send send) {
  while (true) {
    std::size_t got = 0;
    {
      const auto held = lock();
      got = read();
    }
    if (got > 0 && !send(got)) return false;
    if (got < size) return true;
  }
}

}  // namespace armor::solarhmi::sdstream
