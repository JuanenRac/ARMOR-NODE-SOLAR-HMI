// ARMOR-NODE-SOLAR-HMI - what to do at start with what the core dump partition holds. A board can come with other data there (its first firmware used that part of the flash), which is
// reported as a core dump of an impossible size at every start. Pure: tested on a computer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <cstdint>

namespace armor::solarhmi::crash {

enum class Found { kNothing, kDump, kRubbish };   // kRubbish: not erased and not a core dump that checks out

// `first_word` is the start of the partition (a stored dump starts with its size; erased flash reads all ones); `checks_out` is the answer of the system's own check of the dump.
inline Found found(std::uint32_t first_word, std::uint32_t partition_bytes, bool checks_out) {
  if (first_word == 0xFFFFFFFFu) return Found::kNothing;
  if (first_word == 0 || first_word > partition_bytes) return Found::kRubbish;
  return checks_out ? Found::kDump : Found::kRubbish;
}

}  // namespace armor::solarhmi::crash
