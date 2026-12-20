// ARMOR-NODE-SOLAR-HMI - what to do at start with what the core dump partition holds. A board can come with other data there (its first firmware used that part of the flash), which is
// reported as a core dump of an impossible size at every start. Pure: tested on a computer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstdint>
#include <cstdio>
#include <string>

namespace armor::solarhmi::crash {

enum class Found { kNothing, kDump, kRubbish };   // kRubbish: not erased and not a core dump that checks out

// `first_word` is the start of the partition (a stored dump starts with its size; erased flash reads all ones); `checks_out` is the answer of the system's own check of the dump.
inline Found found(std::uint32_t first_word, std::uint32_t partition_bytes, bool checks_out) {
  if (first_word == 0xFFFFFFFFu) return Found::kNothing;
  if (first_word == 0 || first_word > partition_bytes) return Found::kRubbish;
  return checks_out ? Found::kDump : Found::kRubbish;
}


// What is kept of a run in memory that a restart does not erase (a power cut does), so that the next start can say how it ended.
struct RunRecord {
  std::uint32_t magic, uptime_s, internal_free, internal_least, dma_largest, failed, failed_bytes, check;
};
constexpr std::uint32_t kRunMagic = 0x52554E31u;

inline std::uint32_t run_check(const RunRecord& r) {
  std::uint32_t sum = 2166136261u;
  const std::uint32_t words[] = {r.magic, r.uptime_s, r.internal_free, r.internal_least, r.dma_largest, r.failed, r.failed_bytes};
  for (const std::uint32_t word : words) sum = (sum ^ word) * 16777619u;
  return sum;
}
inline void seal(RunRecord& r) {
  r.magic = kRunMagic;
  r.check = run_check(r);
}
// Whether the memory holds a record and not whatever a power on left there.
inline bool holds(const RunRecord& r) { return r.magic == kRunMagic && r.check == run_check(r); }

inline std::string run_text(const RunRecord& r) {
  char text[192];
  std::snprintf(text, sizeof text, "ran %u s; internal free %u KB (least %u KB), largest DMA block %u KB, %u allocations failed (the last of %u bytes)",
                static_cast<unsigned>(r.uptime_s), static_cast<unsigned>(r.internal_free >> 10), static_cast<unsigned>(r.internal_least >> 10), static_cast<unsigned>(r.dma_largest >> 10),
                static_cast<unsigned>(r.failed), static_cast<unsigned>(r.failed_bytes));
  return text;
}

}  // namespace armor::solarhmi::crash
