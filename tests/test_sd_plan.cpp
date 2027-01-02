// ARMOR-NODE-SOLAR-HMI host tests - when the microSD card is touched (core/sd_plan.hpp). The card shares its controller with the SDIO link to the radio chip: an empty slot switched
// on must not be looked at in a loop (a board restarted every few minutes when it was tried every ten seconds), and a card that stops answering is let go once, not chased.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <cstdint>

#include <mutex>
#include "check.hpp"
#include "sd_stream.hpp"
#include "sd_plan.hpp"

using namespace armor::solarhmi::sdplan;

namespace {

// The board with the task of the card turning once a second, a slot with or without a card, and the link to the radio, which counts every command sent to the controller for the
// card while it is moving data (in the image those commands wait for the lock of the link, here they are only counted).
struct Board {
  Settings settings;
  Plan plan;
  bool card_in = false;   // a card in the slot
  bool mounted = false;
  bool wanted = true;
  unsigned mounts = 0, checks = 0, releases = 0, bus_touches_without_card = 0;
  std::uint32_t now = 0;

  explicit Board(const Settings& s, std::uint32_t start = 0) : settings(s), plan(s, start), now(start) {}

  void turn() {
    switch (plan.next(now, wanted, mounted)) {
      case Step::kMount:
        ++mounts;
        if (!card_in) ++bus_touches_without_card;
        mounted = card_in;
        plan.mounted(mounted, now);
        break;
      case Step::kCheck:
        ++checks;
        plan.checked(card_in, now);
        if (!card_in) {
          mounted = false;
          ++releases;
        }
        break;
      case Step::kRelease:
        mounted = false;
        ++releases;
        break;
      case Step::kWait:
        break;
    }
  }
  void run_s(unsigned seconds) {
    for (unsigned i = 0; i < seconds; ++i) {
      now += 1000;
      turn();
    }
  }
};

}  // namespace

int main() {
  const Settings defaults;

  // No card, switched on, one hour: the two looks after the start and nothing more. The old rule (every ten seconds) touched the controller 360 times in that hour.
  {
    Board board(defaults);
    board.run_s(3600);
    CHECK(board.mounts == 2 && board.bus_touches_without_card == 2);
    CHECK(board.plan.looks() == 2 && board.plan.tries_left() == 0);
    CHECK(board.checks == 0 && !board.mounted);
  }
  // The first look waits for the radio to take its slot: nothing in the first seconds after the start.
  {
    Board board(defaults);
    board.run_s(7);
    CHECK(board.mounts == 0);
    board.run_s(1);
    CHECK(board.mounts == 1);
    board.run_s(5);
    CHECK(board.mounts == 1);   // the gap between the two looks
    board.run_s(1);
    CHECK(board.mounts == 2);
  }
  // A card that fails its first look (as one did on the board) is mounted by the second.
  {
    Board board(defaults);
    board.run_s(8);
    CHECK(board.mounts == 1 && !board.mounted);
    board.card_in = true;
    board.run_s(6);
    CHECK(board.mounts == 2 && board.mounted);
  }
  // A card in from the start: mounted once, then asked only every five minutes, and a use of the card counts as a check.
  {
    Board board(defaults);
    board.card_in = true;
    board.run_s(3600);
    CHECK(board.mounts == 1 && board.mounted);
    CHECK(board.checks >= 11 && board.checks <= 12);
    Board used(defaults);
    used.card_in = true;
    for (int minute = 0; minute < 60; ++minute) {
      used.run_s(60);
      used.plan.used(used.now);   // the Files page reads it every minute
    }
    CHECK(used.checks == 0 && used.mounted);
  }
  // The card pulled out: let go at the next check, and not looked for again by itself.
  {
    Board board(defaults);
    board.card_in = true;
    board.run_s(20);
    CHECK(board.mounted);
    board.card_in = false;
    board.run_s(3600);
    CHECK(!board.mounted && board.releases == 1 && board.mounts == 1 && board.bus_touches_without_card == 0);
    // put back and asked for by a person: one look mounts it
    board.card_in = true;
    board.plan.ask();
    board.run_s(1);
    CHECK(board.mounted && board.mounts == 2);
  }
  // A person asking: one look per ask, and at most one every ten seconds even when the page asks at every refresh.
  {
    Board board(defaults);
    board.run_s(60);
    CHECK(board.mounts == 2);
    for (int i = 0; i < 600; ++i) {   // ten minutes of a page asking every second
      board.plan.ask();
      board.run_s(1);
    }
    CHECK(board.mounts == 2 + 60);
    board.run_s(3600);   // nobody asks any more: the last ask, made inside the gap, is taken once, and then no look
    CHECK(board.mounts == 63);
    board.plan.ask();
    board.run_s(1);
    CHECK(board.mounts == 64);
  }
  // An ask before the first look waits for the radio, like the looks of the start.
  {
    Board board(defaults);
    board.plan.ask();
    board.run_s(3);
    CHECK(board.mounts == 0);
  }
  // Switched off: a held card is let go and nothing more is touched; switched on again: two new looks.
  {
    Board board(defaults);
    board.card_in = true;
    board.run_s(20);
    board.wanted = false;
    board.run_s(1);
    CHECK(!board.mounted && board.releases == 1);
    board.card_in = false;
    board.plan.ask();   // an ask while off is forgotten
    board.run_s(600);
    CHECK(board.mounts == 1);
    board.wanted = true;
    board.run_s(1);
    CHECK(board.mounts == 2);   // at once: the start delay is long past
    board.run_s(600);
    CHECK(board.mounts == 3 && board.bus_touches_without_card == 2);
  }
  // Off from the start: the controller is never touched for the card.
  {
    Board board(defaults);
    board.wanted = false;
    board.card_in = true;
    board.plan.ask();
    board.run_s(3600);
    CHECK(board.mounts == 0 && board.checks == 0 && board.releases == 0);
  }
  // Settings: no look by itself at all (only when asked), and no check (only the uses tell).
  {
    Settings only_asked;
    only_asked.tries = 0;
    only_asked.check_ms = 0;
    Board board(only_asked);
    board.card_in = true;
    board.run_s(3600);
    CHECK(board.mounts == 0);
    board.plan.ask();
    board.run_s(1);
    CHECK(board.mounted && board.mounts == 1);
    board.run_s(3600);
    CHECK(board.checks == 0);
  }
  // Out-of-range tries are held to 0..5.
  {
    Settings many;
    many.tries = 1000;
    Board board(many);
    board.run_s(3600);
    CHECK(board.mounts == 5);
    Settings negative;
    negative.tries = -3;
    Board none(negative);
    none.run_s(3600);
    CHECK(none.mounts == 0);
  }
  // The millisecond clock wraps after 49 days: the plan keeps its rules across it.
  {
    Board board(defaults, 0xFFFFF000u);
    board.run_s(3600);
    CHECK(board.mounts == 2);
    board.card_in = true;
    board.plan.ask();
    board.run_s(1);
    CHECK(board.mounted);
    board.run_s(3600);
    CHECK(board.checks >= 11 && board.checks <= 12);
  }
  // a download holds the card to read a piece and lets it go while the piece travels
  {
    std::mutex card;
    std::size_t left = 10, sent = 0;
    bool free_while_sending = true;
    const auto read = [&] { const std::size_t got = left < 4 ? left : 4; left -= got; return got; };
    const bool whole = armor::solarhmi::sdstream::pieces(4, [&] { return std::unique_lock<std::mutex>(card); }, read, [&](std::size_t got) {
      std::unique_lock<std::mutex> other(card, std::try_to_lock);   // the screen asking for the card meanwhile
      free_while_sending = free_while_sending && other.owns_lock();
      sent += got;
      return true;
    });
    CHECK(whole && free_while_sending && sent == 10);
    left = 10;
    CHECK(!armor::solarhmi::sdstream::pieces(4, [&] { return std::unique_lock<std::mutex>(card); }, read, [](std::size_t) { return false; }));
    CHECK(left == 6);   // the other side went away: no more is read
    armor::solarhmi::sdstream::Users users;
    CHECK(!users.any());
    users.enter();
    users.enter();
    users.leave();
    CHECK(users.any());
    users.leave();
    CHECK(!users.any());
  }
  FINISH("test_sd_plan");
}
