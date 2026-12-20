// ARMOR-NODE-SOLAR-HMI - how far an update has gone: which phase, how many bytes of how many, and the percentage only when the size is known (it is never made up). Pure: tested on a computer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstdint>
#include <string>

namespace armor::solarhmi::update_progress {

// kDownload: the image is coming and being written; kVerify: all of it arrived and is being checked (hash, signature, board, version). The restart that follows is a state of
// main/update_check.cpp.
enum class Phase { kIdle, kDownload, kVerify };

struct Progress {
  Phase phase = Phase::kIdle;
  std::uint32_t done = 0;    // bytes received
  std::uint32_t total = 0;   // bytes of the image, 0 while the server has not said
  bool stalled = false;      // given up by the watch below; the screen restarts shortly
};

// The watch over an install: none may stay for ever. It is given up when nothing has moved for a while or when the whole takes too long; the screen then says so and restarts with the
// version it has (the other slot is only set to start at the very end of a good install). Times in milliseconds of a 32-bit counter that may wrap.
constexpr std::uint32_t kStallMs = 90u * 1000u;
constexpr std::uint32_t kTotalMs = 15u * 60u * 1000u;
constexpr std::uint32_t kShownMs = 20u * 1000u;   // how long the reason stays on the glass before the restart

inline bool given_up(std::uint32_t started_ms, std::uint32_t moved_ms, std::uint32_t now_ms) {
  return static_cast<std::uint32_t>(now_ms - moved_ms) >= kStallMs || static_cast<std::uint32_t>(now_ms - started_ms) >= kTotalMs;
}

// 0 to 100, rounded down so that 100 is only said when every byte is in; -1 when the size is not known.
inline int percent(std::uint32_t done, std::uint32_t total) {
  if (total == 0) return -1;
  if (done >= total) return 100;
  return static_cast<int>(static_cast<std::uint64_t>(done) * 100u / total);
}

// The size the server announced as a total: what it does not say (0 or an error) is "not known".
inline std::uint32_t total_of(std::int64_t announced) { return announced > 0 && announced <= 0x7FFFFFFF ? static_cast<std::uint32_t>(announced) : 0u; }

// What is written next to the bar: "42 %" while the size is known, "512 KB" while it is not, and nothing outside the download or before the first byte.
inline std::string figure(const Progress& progress) {
  if (progress.phase != Phase::kDownload) return "";
  const int whole = percent(progress.done, progress.total);
  if (whole >= 0) return std::to_string(whole) + " %";
  return progress.done == 0 ? std::string() : std::to_string(progress.done / 1024u) + " KB";
}

// The part of a bar of `width` that is filled; -1: the bar moves instead, as there is nothing to measure.
inline int filled(const Progress& progress, int width) {
  const int whole = progress.phase == Phase::kDownload ? percent(progress.done, progress.total) : -1;
  return whole < 0 ? -1 : width * whole / 100;
}

}  // namespace armor::solarhmi::update_progress
