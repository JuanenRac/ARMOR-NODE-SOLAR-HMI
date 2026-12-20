// ARMOR-NODE-SOLAR-HMI - where the screen reads the server from: the address of the house first, and a public one (off by default) only when the house one does not answer. No
// hardware: main/link.cpp applies it.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The public address is always HTTPS and its certificate is always checked. The password goes to it in one of two cases only: it has a password of its own, typed for that address (the
// certificate is then the one of the fingerprint typed for it, or one the usual authorities vouch for); or it presents the very certificate whose fingerprint is stored for the house
// address, which is the proof that it is the same server. In any other case the public address is not used: a password is never offered to a destination that is not proved.
#pragma once
#include <cstdint>
#include <string>

#include "panel_config.hpp"

namespace armor::solarhmi::route {

struct Endpoint {
  bool tls = false;
  std::string host;
  int port = 0;
  std::string fingerprint;   // "" with TLS: the usual certificate authorities must vouch for the certificate
  std::string password;
  bool remote = false;       // the public address
};

inline Endpoint house(const PanelConfig& config) { return {config.tls, config.host, config.port, config.fingerprint, config.password, false}; }

// Why the public address is not used; "" when it can be.
inline const char* public_refusal(const PanelConfig& config) {
  if (!config.public_on) return "off";
  if (config.public_host.empty()) return "no_host";
  if (!config.public_password.empty()) return "";
  if (config.password.empty() || config.fingerprint.empty()) return "needs_password";
  if (!config.public_fingerprint.empty() && config.public_fingerprint != config.fingerprint) return "needs_password";
  return "";
}

inline bool public_usable(const PanelConfig& config) { return *public_refusal(config) == '\0'; }

// Only meaningful while public_usable().
inline Endpoint outside(const PanelConfig& config) {
  const bool own = !config.public_password.empty();
  return {true, config.public_host, config.public_port, own ? config.public_fingerprint : config.fingerprint, own ? config.public_password : config.password, true};
}

constexpr int kFailuresToMove = 2;                    // turns with no answer at all before the other address is tried
constexpr std::int64_t kHouseAgainMs = 60 * 1000;     // on the public address: how often the house one is tried again

// Which address the next turn goes to. Only "nothing came back" moves it: a refused sign-in, a certificate that answers or any other status never does more than count as an answer.
class Chooser {
 public:
  explicit Chooser(bool public_usable) : usable_(public_usable) {}

  bool on_public() const { return public_; }

  // Before a turn: true when this one goes to the public address. While there, the house address is given a turn now and then.
  bool next_is_public(std::int64_t now_ms) {
    probing_ = public_ && now_ms - probed_ms_ >= kHouseAgainMs;
    if (probing_) probed_ms_ = now_ms;
    return public_ && !probing_;
  }

  // After the turn: `answered` is false when nothing came back.
  void ended(std::int64_t now_ms, bool answered) {
    if (probing_) {
      probing_ = false;
      if (answered) {
        public_ = false;
        failures_ = 0;
      }
      return;
    }
    if (answered) {
      failures_ = 0;
      return;
    }
    if (!usable_ || ++failures_ < kFailuresToMove) return;
    failures_ = 0;
    public_ = !public_;
    probed_ms_ = now_ms;
  }

 private:
  bool usable_;
  bool public_ = false, probing_ = false;
  int failures_ = 0;
  std::int64_t probed_ms_ = 0;
};

}  // namespace armor::solarhmi::route
