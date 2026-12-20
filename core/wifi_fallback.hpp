// ARMOR-NODE-SOLAR-HMI - the backup Wi-Fi network: when the screen changes from the main network to the backup one and back. No hardware: main/wifi_watch.cpp applies it.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The main network is always tried first. When it has not been joined for a while the backup one is tried, and while it cannot be joined either the two are tried in turn with a wait
// that doubles (up to five minutes). While the screen is on the backup network it looks every so often whether the main one is on the air, without leaving the backup one, and only then
// goes back to it. A main network that is seen and cannot be joined (a changed password) is looked for less and less often (up to half an hour), so the screen never goes round and
// round. Once the main network has stayed joined for two minutes every wait is as at the start.
//
// A person may also choose the network by hand (the setting `wifi.prefer`: auto, main or backup). `backup` makes the backup network the home one: it is asked for at once and kept
// while it can be joined, however weak its signal, and only a backup network that cannot be joined is left for the main one, which is then the rescue and is left again for the
// backup one as soon as that is on the air (with the same growing waits). `main` and `auto` both keep the main network as home; `main` also asks for it at once. A choice never
// leaves the screen without a network: the rescue is always there.
#pragma once
#include <cstdint>
#include <string_view>

namespace armor::solarhmi::wififallback {

constexpr std::uint64_t kJoinWaitMs = 30u * 1000u;           // a network not joined for this long is given up for the other one
constexpr std::uint64_t kJoinWaitMaxMs = 5u * 60u * 1000u;
constexpr std::uint64_t kLookEveryMs = 60u * 1000u;          // on the backup network: how often the main one is looked for
constexpr std::uint64_t kLookEveryMaxMs = 30u * 60u * 1000u;
constexpr std::uint64_t kSettledMs = 2u * 60u * 1000u;

enum class Network { kMain, kBackup };
enum class Prefer { kAuto, kMain, kBackup };   // the choice of a person: automatic (main first), the main network, the backup network
enum class Action {
  kNone,
  kJoinMain,
  kJoinBackup,
  kLookForMain,     // search for the main network without leaving the backup one; its result goes to looked()
  kLookForBackup,   // the same the other way round: the backup network is the chosen one and the screen is on the main one meanwhile
};

inline const char* prefer_text(Prefer prefer) { return prefer == Prefer::kMain ? "main" : prefer == Prefer::kBackup ? "backup" : "auto"; }

// "auto", "main" or "backup", nothing else (out is left alone otherwise).
inline bool read_prefer(std::string_view text, Prefer& out) {
  if (text == "auto") out = Prefer::kAuto;
  else if (text == "main") out = Prefer::kMain;
  else if (text == "backup") out = Prefer::kBackup;
  else return false;
  return true;
}

// What the button of the screen asks for: the network the screen is not on.
inline Prefer other_choice(Network now) { return now == Network::kBackup ? Prefer::kMain : Prefer::kBackup; }

class Watch {
 public:
  explicit Watch(bool has_backup) : has_backup_(has_backup) {}

  Network network() const { return network_; }
  Prefer prefer() const { return prefer_; }
  // The network the screen stays on while it can be joined.
  Network home() const { return prefer_ == Prefer::kBackup ? Network::kBackup : Network::kMain; }

  // A change of the choice. `main` or `backup` asks for the network chosen at once when the screen is on the other one (the waits start again); `auto` moves nothing.
  Action set_prefer(std::uint64_t now_ms, Prefer prefer) {
    if (prefer == prefer_) return Action::kNone;
    prefer_ = prefer;
    returning_ = false;
    look_every_ms_ = kLookEveryMs;
    if (!has_backup_ || prefer == Prefer::kAuto || network_ == home()) return Action::kNone;   // auto moves nothing: the usual look for the main network brings the screen back
    network_ = home();
    started_ = true;
    joined_ = false;
    since_ms_ = now_ms;
    join_wait_ms_ = kJoinWaitMs;
    return joining(network_);
  }

  // The network asked for was asked for again by hand (the refresh icon): the wait for it starts over, as after a change.
  void asked_again(std::uint64_t now_ms) {
    started_ = true;
    joined_ = false;
    since_ms_ = now_ms;
    join_wait_ms_ = kJoinWaitMs;
  }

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
      if (network_ == home()) {
        if (now_ms - joined_since_ms_ >= kSettledMs) look_every_ms_ = kLookEveryMs;
        returning_ = false;
        return Action::kNone;
      }
      if (now_ms - last_look_ms_ < look_every_ms_) return Action::kNone;
      last_look_ms_ = now_ms;
      return home() == Network::kMain ? Action::kLookForMain : Action::kLookForBackup;
    }
    if (joined_) {   // the network was lost: the wait for it starts now
      joined_ = false;
      since_ms_ = now_ms;
    }
    if (now_ms - since_ms_ < join_wait_ms_) return Action::kNone;
    since_ms_ = now_ms;
    if (network_ == home()) {
      network_ = home() == Network::kMain ? Network::kBackup : Network::kMain;
      if (returning_) {   // the home network was on the air and could not be joined: it is looked for less often
        returning_ = false;
        look_every_ms_ = doubled(look_every_ms_, kLookEveryMaxMs);
      }
      return joining(network_);
    }
    network_ = home();
    join_wait_ms_ = doubled(join_wait_ms_, kJoinWaitMaxMs);   // neither answers: each turn is waited for longer
    return joining(network_);
  }

  // The answer of the search asked by kLookForMain or kLookForBackup: whether the home network is on the air.
  Action looked(std::uint64_t now_ms, bool home_seen) {
    if (network_ == home() || !home_seen) return Action::kNone;
    network_ = home();
    returning_ = true;
    joined_ = false;
    since_ms_ = now_ms;
    join_wait_ms_ = kJoinWaitMs;
    return joining(network_);
  }

 private:
  static std::uint64_t doubled(std::uint64_t value, std::uint64_t most) { return value * 2 > most ? most : value * 2; }
  static Action joining(Network network) { return network == Network::kBackup ? Action::kJoinBackup : Action::kJoinMain; }

  bool has_backup_;
  bool started_ = false, joined_ = false, returning_ = false;
  Network network_ = Network::kMain;
  Prefer prefer_ = Prefer::kAuto;
  std::uint64_t since_ms_ = 0, joined_since_ms_ = 0, last_look_ms_ = 0;
  std::uint64_t join_wait_ms_ = kJoinWaitMs, look_every_ms_ = kLookEveryMs;
};

}  // namespace armor::solarhmi::wififallback
