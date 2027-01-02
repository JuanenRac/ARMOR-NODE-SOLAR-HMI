// ARMOR-NODE-SOLAR-HMI - one update at a time: the screen's own firmware (from GitHub, the server, the card, a browser or a copy of a slot) and the firmware of the radio chip. The end of any of them restarts the
// board, so none starts while another is on its way. Pure: tested on a computer (tests/test_update_confirm.cpp).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <atomic>

namespace armor::solarhmi::update_gate {

class Gate {
 public:
  bool take() { return !held_.exchange(true); }
  void release() { held_.store(false); }

 private:
  std::atomic<bool> held_{false};
};

class Hold {
 public:
  explicit Hold(Gate& gate) : gate_(gate), owns_(gate.take()) {}
  ~Hold() { if (owns_) gate_.release(); }
  Hold(const Hold&) = delete;
  Hold& operator=(const Hold&) = delete;
  bool owns() const { return owns_; }

 private:
  Gate& gate_;
  bool owns_;
};

inline Gate& screen() {
  static Gate gate;
  return gate;
}

}  // namespace armor::solarhmi::update_gate
