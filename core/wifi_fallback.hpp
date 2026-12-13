// ARMOR-NODE-SOLAR-HMI - the backup Wi-Fi network: when the screen changes from the main network to the backup one and back. No hardware: main/wifi_watch.cpp applies it.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
//
// The main network is always tried first. When it has not been joined for a while the backup one is tried, and while it cannot be joined either the two are tried in turn with a wait
// that doubles (up to five minutes). While the screen is on the backup network it looks every so often whether the main one is on the air, without leaving the backup one, and only then
// goes back to it. A main network that is seen and cannot be joined (a changed password) is looked for less and less often (up to half an hour), so the screen never goes round and
// round. Once the main network has stayed joined for two minutes every wait is as at the start.
#pragma once
#include <cstdint>

namespace armor::solarhmi::wififallback {

constexpr std::uint64_t kJoinWaitMs = 30u * 1000u;           // a network not joined for this long is given up for the other one
constexpr std::uint64_t kJoinWaitMaxMs = 5u * 60u * 1000u;
constexpr std::uint64_t kLookEveryMs = 60u * 1000u;          // on the backup network: how often the main one is looked for
constexpr std::uint64_t kLookEveryMaxMs = 30u * 60u * 1000u;
constexpr std::uint64_t kSettledMs = 2u * 60u * 1000u;

enum class Network { kMain, kBackup };
enum class Action {
  kNone,
  kJoinMain,
  kJoinBackup,
  kLookForMain,   // search for the main network without leaving the backup one; its result goes to looked()
};

class Watch {
 public:
  explicit Watch(bool has_backup) : has_backup_(has_backup) {}

  Network network() const { return network_; }

  // One round. `joined`: the network asked for gives an address.
  Action look(std::uint64_t now_ms, bool joined) {
    if (!started_) {
      started_ = true;
      since_ms_ = now_ms;
    }
    if (!has_backup_) return Action::kNone;
    if (joined) {
      if (!joined_) {
        joined_ = true;
        joined_since_ms_ = now_ms;
        last_look_ms_ = now_ms;
      }
      join_wait_ms_ = kJoinWaitMs;
      if (network_ == Network::kMain) {
        if (now_ms - joined_since_ms_ >= kSettledMs) look_every_ms_ = kLookEveryMs;
        returning_ = false;
        return Action::kNone;
      }
      if (now_ms - last_look_ms_ < look_every_ms_) return Action::kNone;
      last_look_ms_ = now_ms;
      return Action::kLookForMain;
    }
    if (joined_) {   // the network was lost: the wait for it starts now
      joined_ = false;
      since_ms_ = now_ms;
    }
    if (now_ms - since_ms_ < join_wait_ms_) return Action::kNone;
    since_ms_ = now_ms;
    if (network_ == Network::kMain) {
      network_ = Network::kBackup;
      if (returning_) {   // the main one was on the air and could not be joined: it is looked for less often
        returning_ = false;
        look_every_ms_ = doubled(look_every_ms_, kLookEveryMaxMs);
      }
      return Action::kJoinBackup;
    }
    network_ = Network::kMain;
    join_wait_ms_ = doubled(join_wait_ms_, kJoinWaitMaxMs);   // neither answers: each turn is waited for longer
    return Action::kJoinMain;
  }

  // The answer of the search asked by kLookForMain.
  Action looked(std::uint64_t now_ms, bool main_seen) {
    if (network_ != Network::kBackup || !main_seen) return Action::kNone;
    network_ = Network::kMain;
    returning_ = true;
    joined_ = false;
    since_ms_ = now_ms;
    join_wait_ms_ = kJoinWaitMs;
    return Action::kJoinMain;
  }

 private:
  static std::uint64_t doubled(std::uint64_t value, std::uint64_t most) { return value * 2 > most ? most : value * 2; }

  bool has_backup_;
  bool started_ = false, joined_ = false, returning_ = false;
  Network network_ = Network::kMain;
  std::uint64_t since_ms_ = 0, joined_since_ms_ = 0, last_look_ms_ = 0;
  std::uint64_t join_wait_ms_ = kJoinWaitMs, look_every_ms_ = kLookEveryMs;
};

}  // namespace armor::solarhmi::wififallback
