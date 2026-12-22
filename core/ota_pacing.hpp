// ARMOR-NODE-SOLAR-HMI - the pace of an image written to the flash while it is downloaded: a pause and a watchdog feed after every block, and a breadcrumb of the last step and byte that
// survives the restart. Pure: the pause, the feed and the breadcrumb are hooks, so a computer tests the whole loop against a slow or cut transport. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace armor::solarhmi::ota_pacing {

// ---- the settings (CONFIG_SOLAR_OTA_BLOCK_BYTES and CONFIG_SOLAR_OTA_PAUSE_MS, from main/Kconfig.projbuild) ----
constexpr std::size_t kMinBlock = 1024;
constexpr std::size_t kMaxBlock = 16384;
constexpr std::size_t kDefaultBlock = 4096;   // one sector of the flash

struct Settings {
  std::size_t block_bytes = kDefaultBlock;
  std::uint32_t pause_ms = 20;
  std::uint32_t tick_hz = 1000;
};

// A block size that is a whole number of KiB between kMinBlock and kMaxBlock; anything else falls back to the default (a zero or a huge value never reaches a buffer).
inline std::size_t clamp_block(std::size_t wanted) {
  if (wanted < kMinBlock || wanted > kMaxBlock || wanted % 1024 != 0) return kDefaultBlock;
  return wanted;
}

// The pause as RTOS ticks: rounded up, and never less than one tick, so that a pause of 0 still hands the processor over.
inline std::uint32_t pause_ticks(std::uint32_t pause_ms, std::uint32_t tick_hz) {
  const std::uint64_t ticks = (static_cast<std::uint64_t>(pause_ms) * tick_hz + 999u) / 1000u;
  return ticks < 1 ? 1u : static_cast<std::uint32_t>(ticks);
}

// ---- the breadcrumb: kept in memory that a restart without power loss does not erase ----
enum class Step : std::uint8_t { kNone = 0, kBegin = 1, kRead = 2, kWrite = 3, kPause = 4, kVerify = 5, kDone = 6 };

constexpr std::uint32_t kCrumbMagic = 0x0AC0B5A1u;

struct Crumb {
  std::uint32_t magic = 0;
  std::uint32_t step = 0;     // a Step
  std::uint32_t bytes = 0;    // bytes written to the slot when the step began
  std::uint32_t blocks = 0;   // blocks written
  std::uint32_t at_ms = 0;    // milliseconds since the install began
  std::uint32_t check = 0;
};

inline std::uint32_t crumb_check(const Crumb& c) { return (c.magic ^ (c.step * 2654435761u) ^ (c.bytes * 40503u) ^ (c.blocks * 7919u) ^ c.at_ms) + 0x5Au; }

inline Crumb make_crumb(Step step, std::uint32_t bytes, std::uint32_t blocks, std::uint32_t at_ms) {
  Crumb c;
  c.magic = kCrumbMagic;
  c.step = static_cast<std::uint32_t>(step);
  c.bytes = bytes;
  c.blocks = blocks;
  c.at_ms = at_ms;
  c.check = crumb_check(c);
  return c;
}

// Kept memory that was never written (or was damaged) does not hold a crumb.
inline bool valid(const Crumb& c) { return c.magic == kCrumbMagic && c.step >= 1 && c.step <= 6 && c.check == crumb_check(c); }

// A crumb that says an install was under way: after a good one (kDone) or none, there is nothing to tell.
inline bool interrupted(const Crumb& c) { return valid(c) && c.step != static_cast<std::uint32_t>(Step::kDone); }

inline const char* step_name(std::uint32_t step) {
  switch (static_cast<Step>(step)) {
    case Step::kBegin: return "begin";
    case Step::kRead: return "read";
    case Step::kWrite: return "write";
    case Step::kPause: return "pause";
    case Step::kVerify: return "verify";
    case Step::kDone: return "done";
    default: return "none";
  }
}

// Short, plain ASCII, for the log, the About page and the web status: "update stopped at step write, 1310720 bytes, block 320, 61234 ms after its start".
inline std::string describe(const Crumb& c) {
  if (!valid(c)) return "";
  return std::string("update stopped at step ") + step_name(c.step) + ", " + std::to_string(c.bytes) + " bytes, block " + std::to_string(c.blocks) + ", " + std::to_string(c.at_ms) +
         " ms after its start";
}

// ---- what the loop needs from the board ----
struct Hooks {
  virtual ~Hooks() = default;
  virtual void delay_ticks(std::uint32_t ticks) = 0;   // gives the processor to the other tasks
  virtual void feed() = 0;                             // tells the watchdog of this task that it lives
  virtual void mark(Step step, std::uint32_t bytes, std::uint32_t blocks) = 0;   // writes the breadcrumb
};

class Pacer {
 public:
  Pacer(Hooks& hooks, const Settings& settings) : hooks_(hooks), settings_(settings) {}
  std::size_t block() const { return clamp_block(settings_.block_bytes); }
  std::uint32_t blocks() const { return blocks_; }
  void begin() { hooks_.mark(Step::kBegin, 0, 0); }
  void reading(std::size_t total) { hooks_.mark(Step::kRead, static_cast<std::uint32_t>(total), blocks_); }
  void writing(std::size_t total) { hooks_.mark(Step::kWrite, static_cast<std::uint32_t>(total), blocks_); }
  // After a block is in the flash: the watchdog is fed and the processor is given away for the configured pause.
  void written(std::size_t total) {
    ++blocks_;
    hooks_.mark(Step::kPause, static_cast<std::uint32_t>(total), blocks_);
    hooks_.feed();
    hooks_.delay_ticks(pause_ticks(settings_.pause_ms, settings_.tick_hz));
    hooks_.feed();
  }
  void verifying(std::size_t total) { hooks_.mark(Step::kVerify, static_cast<std::uint32_t>(total), blocks_); }
  void done(std::size_t total) { hooks_.mark(Step::kDone, static_cast<std::uint32_t>(total), blocks_); }

 private:
  Hooks& hooks_;
  Settings settings_;
  std::uint32_t blocks_ = 0;
};

struct Outcome {
  std::string error;   // "" when the data ended well; "cut", "too_big", "ota_write" or "stalled"
  std::size_t total = 0;
};

// The loop of a download: `read(buffer, size)` gives the bytes read (0 at the end, below 0 when it broke), `write(buffer, size)` puts them in the slot (false on failure) and `stop()` says that
// the watch gave up. `complete()` says whether the end of the data was the whole of it. Every block is followed by the pause and the feed of the pacer.
template <class Read, class Write, class Stop, class Complete>
Outcome pump(Pacer& pacer, char* buffer, std::size_t limit, Read read, Write write, Stop stop, Complete complete) {
  Outcome out;
  pacer.begin();
  while (true) {
    pacer.reading(out.total);
    const int got = read(buffer, pacer.block());
    if (got < 0) { out.error = "cut"; break; }
    if (got == 0) {
      if (!complete()) out.error = "cut";
      break;
    }
    if (out.total + static_cast<std::size_t>(got) > limit) { out.error = "too_big"; break; }
    pacer.writing(out.total + static_cast<std::size_t>(got));
    if (!write(buffer, static_cast<std::size_t>(got))) { out.error = "ota_write"; break; }
    out.total += static_cast<std::size_t>(got);
    if (stop()) { out.error = "stalled"; break; }
    pacer.written(out.total);
  }
  return out;
}

}  // namespace armor::solarhmi::ota_pacing
