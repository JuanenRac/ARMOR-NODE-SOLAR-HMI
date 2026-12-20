// ARMOR-NODE-SOLAR-HMI - a fixed address that is wrong: the rules by which the screen opens a temporary rescue Wi-Fi network so that the address can be corrected, and closes it again.
// No hardware. Nothing here has run on a board.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// A fixed address counts as an address whether or not it is any good, so a screen whose gateway moved or whose address was mistyped can only be reached again by cable or by erasing it. With
// rescue.on (off by default), a fixed address on the cable or on the Wi-Fi, and the image with the radio, the screen looks every few seconds whether anything on its network answers it: a ping to
// the gateway, or the gateway's answer to an address (ARP) request, which a router that refuses pings still gives. When nothing has answered without a break for rescue.seconds, it opens a
// rescue network with a password it makes up at that moment (never an open one) and shows the name and the password on the board check page and in the console. When the gateway answers again a
// few rounds in a row, the network is closed. One answer starts the count again, so a short outage never opens it. Nothing is erased.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

#include "auth.hpp"

namespace armor::solarhmi::gatewayrescue {

constexpr int kMinAfterS = 120, kMaxAfterS = 3600, kDefaultAfterS = 300;
constexpr std::uint32_t kProbeEveryMs = 15u * 1000u;
constexpr std::uint64_t kGraceMs = 120u * 1000u;   // after a start nothing is judged: the cable, the Wi-Fi and the router are still coming up
constexpr int kGoodRoundsToClose = 3;              // answered rounds in a row before the network is closed: a link that comes and goes does not take the person's connection away
constexpr std::size_t kPasswordLength = 10;        // symbols of the made-up password (the setup-code alphabet); WPA2 needs at least 8

constexpr bool after_valid(int seconds) { return seconds >= kMinAfterS && seconds <= kMaxAfterS; }

// Whether the screen needs the rule at all: the setting is on, the image has the radio (the rescue network is a Wi-Fi access point) and at least one interface has a usable fixed address.
inline bool applies(bool enabled, bool radio_in_image, bool fixed_cable, bool fixed_wifi) { return enabled && radio_in_image && (fixed_cable || fixed_wifi); }

// One sign of life is enough.
inline bool answered(bool ping, bool arp) { return ping || arp; }

// A ping round has answered when at least one of its requests got a reply (a missing reply count of zero is silence).
inline bool ping_round_answered(std::uint32_t replies) { return replies > 0; }

// The name of the rescue network: the name of the board and the last digits of its address, so that two screens side by side can be told apart. `mac_tail` is the last three bytes of the
// Wi-Fi station address.
inline std::string rescue_ssid(const std::uint8_t* mac_tail) {
  static const char digits[] = "0123456789ABCDEF";
  std::string out = "ARMOR-SOLAR-";
  for (int i = 0; i < 3; ++i) {
    out += digits[mac_tail[i] >> 4];
    out += digits[mac_tail[i] & 0x0F];
  }
  return out;
}

// The password of this opening: ten symbols of the setup-code alphabet from the random bytes the caller gives (at least kPasswordLength). It is made up at each opening, kept only in
// memory and shown on the screen's board check page: who can read it is who is in front of the screen (or on its serial console).
inline std::string rescue_password(const std::uint8_t* random_bytes, std::size_t length) {
  if (random_bytes == nullptr || length < kPasswordLength) return std::string();
  return auth::setup_code_from(random_bytes, kPasswordLength);
}

enum class Action {
  kNone,
  kOpen,    // open the rescue network now
  kClose,   // the gateway is back: close it
};

class Watch {
 public:
  explicit Watch(int after_s) : after_ms_(static_cast<std::uint64_t>(after_s < kMinAfterS ? kMinAfterS : after_s > kMaxAfterS ? kMaxAfterS : after_s) * 1000u) {}

  // One round. `answered`: something answered. `keep_open`: something that must not be cut is going on over the screen (a firmware update).
  Action look(std::uint64_t now_ms, bool answered, bool keep_open) {
    if (open_) {
      if (!answered) {
        good_ = 0;
        return Action::kNone;
      }
      if (good_ < kGoodRoundsToClose) ++good_;
      if (good_ < kGoodRoundsToClose || keep_open) return Action::kNone;
      open_ = false;
      failing_ = false;
      good_ = 0;
      return Action::kClose;
    }
    if (now_ms < kGraceMs || answered) {
      failing_ = false;
      return Action::kNone;
    }
    if (!failing_) {
      failing_ = true;
      since_ms_ = now_ms;
    }
    if (now_ms - since_ms_ < after_ms_) return Action::kNone;
    open_ = true;
    good_ = 0;
    return Action::kOpen;
  }
  // The network could not be opened: it is asked for again at the next round.
  void open_failed() { open_ = false; }
  bool open() const { return open_; }

 private:
  std::uint64_t after_ms_;
  std::uint64_t since_ms_ = 0;
  int good_ = 0;
  bool failing_ = false, open_ = false;
};

// The screen's own address on the rescue network (192.168.4.1, host order).
constexpr std::uint32_t kRescueAddress = 0xC0A80401u;

// Whether a ping to this gateway says anything about the screen's network. While the rescue network is open, a gateway with the same address as the screen's own on it is answered by the
// screen itself, which would close the network a few rounds after opening it; the ARP answer still counts.
inline bool ping_tells(bool open, std::uint32_t gateway) { return !(open && gateway == kRescueAddress); }

}  // namespace armor::solarhmi::gatewayrescue
