// ARMOR-NODE-SOLAR-HMI host tests - the pace of an update written to the flash (core/ota_pacing.hpp), against a simulated transport that is slow or cut and a simulated watchdog.
// evidence=simulator: nothing here has run on a board.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "check.hpp"
#include "ota_pacing.hpp"

using namespace armor::solarhmi::ota_pacing;

namespace {

// A board that only keeps time: reading, writing and the pause cost milliseconds; the watchdog bites when it is not fed for `limit_ms`.
struct SimBoard : Hooks {
  std::uint32_t now_ms = 0, last_feed_ms = 0, max_gap_ms = 0, feeds = 0, delays = 0, min_delay_ticks = 0xFFFFFFFFu;
  std::uint32_t tick_ms = 1;
  Crumb crumb;
  std::vector<Step> steps;
  void delay_ticks(std::uint32_t ticks) override {
    ++delays;
    min_delay_ticks = std::min(min_delay_ticks, ticks);
    now_ms += ticks * tick_ms;
  }
  void feed() override {
    ++feeds;
    max_gap_ms = std::max(max_gap_ms, now_ms - last_feed_ms);
    last_feed_ms = now_ms;
  }
  void mark(Step step, std::uint32_t bytes, std::uint32_t blocks) override {
    crumb = make_crumb(step, bytes, blocks, now_ms);
    steps.push_back(step);
  }
  void close() { max_gap_ms = std::max(max_gap_ms, now_ms - last_feed_ms); }
};

// A transport that gives `total` bytes in pieces of at most `piece`, each costing `read_ms`, and breaks (or stalls to a stop) after `cut_at` bytes.
struct SimTransport {
  std::size_t total, piece, cut_at, sent = 0;
  std::uint32_t read_ms = 0;
  int read(SimBoard& board, char* buffer, std::size_t size) {
    board.now_ms += read_ms;
    if (sent >= cut_at) return -1;
    const std::size_t now = std::min({size, piece, total - sent, cut_at - sent});
    std::memset(buffer, 0xE9, now);
    sent += now;
    return static_cast<int>(now);
  }
};

struct Run {
  Outcome outcome;
  std::size_t flash = 0;
  std::size_t stop_after = ~static_cast<std::size_t>(0);
};

Run go(SimBoard& board, SimTransport& net, const Settings& settings, std::uint32_t write_ms, std::size_t limit, std::size_t stop_after = ~static_cast<std::size_t>(0)) {
  Pacer pacer(board, settings);
  std::vector<char> buffer(pacer.block());
  Run run;
  run.outcome = pump(
      pacer, buffer.data(), limit, [&](char* at, std::size_t size) { return net.read(board, at, size); },
      [&](const char*, std::size_t size) {
        board.now_ms += write_ms;   // the erase and the write of one block
        run.flash += size;
        return true;
      },
      [&] { return run.flash >= stop_after; }, [&] { return net.sent == net.total; });
  board.close();
  return run;
}

}  // namespace

int main() {
  // settings: blocks are whole KiB inside the limits, the pause is at least one tick
  CHECK(clamp_block(4096) == 4096);
  CHECK(clamp_block(0) == kDefaultBlock);
  CHECK(clamp_block(512) == kDefaultBlock);
  CHECK(clamp_block(1000000) == kDefaultBlock);
  CHECK(clamp_block(4097) == kDefaultBlock);
  CHECK(clamp_block(16384) == 16384);
  CHECK(pause_ticks(0, 1000) == 1);
  CHECK(pause_ticks(20, 1000) == 20);
  CHECK(pause_ticks(20, 100) == 2);
  CHECK(pause_ticks(1, 100) == 1);   // rounded up, never lost
  CHECK(pause_ticks(15, 100) == 2);

  // the breadcrumb: valid when sealed, not when damaged or never written; "done" tells nothing
  const Crumb fresh = make_crumb(Step::kWrite, 1310720, 320, 61234);
  CHECK(valid(fresh));
  CHECK(interrupted(fresh));
  CHECK(!valid(Crumb{}));
  Crumb damaged = fresh;
  damaged.bytes ^= 4;
  CHECK(!valid(damaged));
  CHECK(!interrupted(damaged));
  CHECK(!interrupted(make_crumb(Step::kDone, 10, 1, 1)));
  CHECK(describe(fresh) == "update stopped at step write, 1310720 bytes, block 320, 61234 ms after its start");
  CHECK(describe(Crumb{}).empty());

  // a whole image of 2 MB over a fast link: every block is followed by a pause and a feed, and the watchdog never goes without one for long
  {
    SimBoard board;
    SimTransport net{2 * 1024 * 1024, 4096, ~static_cast<std::size_t>(0), 0, 0};
    Settings settings;
    const Run run = go(board, net, settings, 40, 6 * 1024 * 1024);
    CHECK(run.outcome.error.empty());
    CHECK(run.outcome.total == 2u * 1024 * 1024);
    CHECK(run.flash == run.outcome.total);
    CHECK(board.delays == 512);          // one pause per 4 KB block
    CHECK(board.feeds == 2 * 512);       // fed before and after each pause
    CHECK(board.min_delay_ticks == 20);  // the configured 20 ms at 1000 Hz
    CHECK(board.max_gap_ms <= 40 + 20 + 1);   // the longest the watchdog went unfed: one flash write and one pause
    CHECK(board.crumb.step == static_cast<std::uint32_t>(Step::kRead));   // the last mark is the read that found the end
    CHECK(board.crumb.bytes == 2u * 1024 * 1024);
    CHECK(board.steps.front() == Step::kBegin);
  }

  // a slow link (short pieces, 30 ms each) still feeds after every block written; blocks follow the pieces
  {
    SimBoard board;
    SimTransport net{300000, 700, ~static_cast<std::size_t>(0), 0, 30};
    Settings settings;
    settings.pause_ms = 5;
    const Run run = go(board, net, settings, 10, 1u << 24);
    CHECK(run.outcome.error.empty());
    CHECK(board.feeds == 2 * board.delays);
    CHECK(board.delays == (300000 + 699) / 700);
    CHECK(board.max_gap_ms <= 30 + 10 + 5 + 1);
  }

  // without the pace (no pause, no feed) the same download would leave the watchdog unfed for the whole of it: the model is able to see that
  {
    SimBoard board;
    board.now_ms = 0;
    SimTransport net{1024 * 1024, 4096, ~static_cast<std::size_t>(0), 0, 2};
    for (std::size_t at = 0; at < net.total; at += 4096) board.now_ms += 2 + 40;
    board.close();
    CHECK(board.max_gap_ms > 10000);
  }

  // a link that breaks at about 1.3 MB: the error is "cut", and the breadcrumb is the read that never came back, with the bytes already in the flash
  {
    SimBoard board;
    SimTransport net{4 * 1024 * 1024, 4096, 1363148, 0, 0};
    Settings settings;
    const Run run = go(board, net, settings, 40, 6 * 1024 * 1024);
    CHECK(run.outcome.error == "cut");
    CHECK(run.outcome.total == 1363148);
    CHECK(board.crumb.step == static_cast<std::uint32_t>(Step::kRead));
    CHECK(board.crumb.bytes == 1363148);
    CHECK(interrupted(board.crumb));
    CHECK(describe(board.crumb).find("step read, 1363148 bytes") != std::string::npos);
  }

  // a chip that stops inside the write: the last mark is the write step with the byte it was about to reach
  {
    SimBoard board;
    SimTransport net{4 << 20, 4096, ~static_cast<std::size_t>(0), 0, 0};
    Settings settings;
    Pacer pacer(board, settings);
    std::vector<char> buffer(pacer.block());
    std::size_t flash = 0;
    int writes = 0;
    pacer.begin();
    // the loop of pump, stopped by hand in the middle of the 321st write (a hang leaves no later step)
    while (true) {
      pacer.reading(flash);
      const int got = net.read(board, buffer.data(), pacer.block());
      pacer.writing(flash + static_cast<std::size_t>(got));
      if (++writes == 321) break;
      flash += static_cast<std::size_t>(got);
      pacer.written(flash);
    }
    CHECK(board.crumb.step == static_cast<std::uint32_t>(Step::kWrite));
    CHECK(board.crumb.bytes == 321u * 4096);
    CHECK(board.crumb.blocks == 320);
  }

  // refusals: more than the slot holds, a write that fails, the watch that gives up
  {
    SimBoard board;
    SimTransport net{1 << 20, 4096, ~static_cast<std::size_t>(0), 0, 0};
    CHECK(go(board, net, Settings{}, 1, 100000).outcome.error == "too_big");
  }
  {
    SimBoard board;
    SimTransport net{1 << 20, 4096, ~static_cast<std::size_t>(0), 0, 0};
    const Run run = go(board, net, Settings{}, 1, 1u << 24, 8192);
    CHECK(run.outcome.error == "stalled");
    CHECK(run.flash == 8192);
  }
  {
    SimBoard board;
    SimTransport net{1 << 20, 4096, ~static_cast<std::size_t>(0), 0, 0};
    Pacer pacer(board, Settings{});
    std::vector<char> buffer(pacer.block());
    const Outcome out = pump(
        pacer, buffer.data(), 1u << 24, [&](char* at, std::size_t size) { return net.read(board, at, size); }, [&](const char*, std::size_t) { return false; }, [] { return false; },
        [] { return true; });
    CHECK(out.error == "ota_write");
    CHECK(out.total == 0);
    CHECK(board.crumb.step == static_cast<std::uint32_t>(Step::kWrite));
  }

  // the end of the data short of the whole is a cut; the end of the whole is not
  {
    SimBoard board;
    SimTransport net{10000, 4096, ~static_cast<std::size_t>(0), 0, 0};
    Pacer pacer(board, Settings{});
    std::vector<char> buffer(pacer.block());
    auto read = [&](char* at, std::size_t size) { return net.sent >= 8192 ? 0 : net.read(board, at, size); };
    const Outcome out = pump(pacer, buffer.data(), 1u << 24, read, [](const char*, std::size_t) { return true; }, [] { return false; }, [&] { return net.sent == net.total; });
    CHECK(out.error == "cut");
    CHECK(out.total == 8192);
  }

  // an absurd block setting never reaches the buffer
  {
    SimBoard board;
    Settings settings;
    settings.block_bytes = 0;
    CHECK(Pacer(board, settings).block() == kDefaultBlock);
    settings.block_bytes = 1u << 30;
    CHECK(Pacer(board, settings).block() == kDefaultBlock);
    settings.block_bytes = 8192;
    CHECK(Pacer(board, settings).block() == 8192);
  }

  FINISH("test_ota_pacing");
}
