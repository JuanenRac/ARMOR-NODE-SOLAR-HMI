// ARMOR-NODE-SOLAR-HMI - how long the reading link waits before its next turn: the usual wait while the server answers and, after turns that got no answer, a wait that doubles up to a
// limit (a setting), so that a weak network is not asked again and again with new connections. The first answer brings the usual wait back. Pure: tested on a computer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstdint>

namespace armor::solarhmi::backoff {

constexpr int kDefaultCapS = 10;   // the longest wait between two turns while the server does not answer
constexpr int kMinCapS = 2;
constexpr int kMaxCapS = 60;

// `failed_turns`: turns in a row that got no answer; `turn_ms`: the usual wait; `cap_ms`: the limit. Never shorter than the usual wait, never longer than the limit (unless the limit
// is shorter than the usual wait, which then stays).
inline std::int64_t wait_ms(unsigned failed_turns, std::int64_t turn_ms, std::int64_t cap_ms) {
  if (failed_turns == 0 || cap_ms <= turn_ms) return turn_ms;
  std::int64_t wait = turn_ms;
  for (unsigned i = 0; i < failed_turns && wait < cap_ms; ++i) wait *= 2;
  return wait > cap_ms ? cap_ms : wait;
}

}  // namespace armor::solarhmi::backoff
