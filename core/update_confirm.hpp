// ARMOR-NODE-SOLAR-HMI - the verdict on an image that was installed over the network and is still on probation: confirm it, go on waiting, or go back to the previous one. An image that
// brings the screen up but gets no address could only be rescued by cable, so it is not confirmed. Pure: tested on a computer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstdint>

namespace armor::solarhmi::update_confirm {

constexpr std::uint32_t kMinRunS = 60;   // no image is confirmed before it has run this long

enum class Verdict {
  kNothing,   // not on probation: a normal start, an image written by cable or one already confirmed
  kWait,
  kConfirm,
  kGoBack,
};

struct Facts {
  bool pending = false;        // the boot loader says the running image is still to be confirmed
  bool screen_up = false;
  bool needs_address = false;  // a network is set up that should give the screen an address
  bool has_address = false;    // right now, from the cable or the radio
  std::uint32_t up_s = 0;      // seconds since the start
};

inline Verdict judge(const Facts& facts, std::uint32_t deadline_s) {
  if (!facts.pending) return Verdict::kNothing;
  if (facts.up_s < kMinRunS) return Verdict::kWait;
  if (facts.screen_up && (facts.has_address || !facts.needs_address)) return Verdict::kConfirm;
  return facts.up_s >= deadline_s ? Verdict::kGoBack : Verdict::kWait;
}

// What is missing, for the log.
inline const char* missing(const Facts& facts) {
  if (!facts.screen_up) return "the screen did not start";
  if (facts.needs_address && !facts.has_address) return "no address from the network";
  return "nothing";
}

}  // namespace armor::solarhmi::update_confirm
