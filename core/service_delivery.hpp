// ARMOR-NODE-SOLAR-HMI - handing the orders of the battery service mode kept by the screen to ARMOR-SERVER (POST /api/v1/panel/solar/service), one at a time and in their order. What each answer means: taken,
// to be tried again later (no answer, not signed in, too many, the server has a fault, the option off) or refused; an order that is still refused after many tries is let go so that it cannot hold the
// rest for ever. Pure: tested on a computer (tests/test_service_delivery.cpp).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstdint>
#include <string>

namespace armor::solarhmi::service_delivery {

constexpr const char* kPath = "/api/v1/panel/solar/service";
constexpr std::int64_t kRetryMs = 10000;   // between two tries of the same order (the node needs a moment to say where it is before the next step is taken)
constexpr int kTries = 30;                 // refusals before an order is let go (five minutes)

enum class Verdict { kTaken, kLater, kRefused };

// What the screen does with the order it offered: keeps it, drops it as taken, or drops it because the server would not have it (and says so).
enum class Handover { kKeep, kTaken, kLetGo };

inline bool says(const std::string& body, const char* code) { return body.find(std::string("\"") + code + "\"") != std::string::npos; }

inline Verdict verdict(int status, const std::string& body, const std::string& order = std::string()) {
  if (status == 200 || status == 202) return Verdict::kTaken;
  if (status <= 0 || status == 401 || status == 429 || status >= 500) return Verdict::kLater;
  if (status == 403 && says(body, "service_disabled")) return Verdict::kLater;   // the option may be turned on later
  if (status == 409 && !order.empty() && order.find("\"op\":\"start\"") == std::string::npos) {
    if (says(body, "busy")) return Verdict::kLater;   // the server still waits for the node to answer the order before
    // the node goes to "verifying" by itself: a step there that the server can no longer take is done
    if (says(body, "wrong_phase") && order.find("\"to\":\"verifying\"") != std::string::npos) return Verdict::kTaken;
  }
  return Verdict::kRefused;
}

class Sender {
 public:
  // The oldest order that waits, as the screen says it now ("": none). Offering the same one again changes nothing.
  void offer(const std::string& order) {
    if (order == order_) return;
    order_ = order;
    tries_ = 0;
    next_ms_ = 0;
    done_ = false;
    refused_ = false;
  }
  // The order to send now, or "".
  std::string due(std::int64_t now_ms) const { return !order_.empty() && !done_ && now_ms >= next_ms_ ? order_ : std::string(); }
  // The answer to an order that was sent; one that is no longer the offered one is ignored.
  void answered(const std::string& sent, int status, const std::string& body, std::int64_t now_ms) {
    if (sent != order_ || done_) return;
    const Verdict v = verdict(status, body, sent);
    next_ms_ = now_ms + kRetryMs;
    if (v == Verdict::kTaken) done_ = true;
    else if (v == Verdict::kRefused && status == 403 && says(body, "administrator_needed")) done_ = refused_ = true;   // the screen is never an administrator there: no use asking again
    else if (v == Verdict::kRefused && ++tries_ >= kTries) done_ = refused_ = true;
  }
  // Whether this order has been dealt with (the screen takes it out of its outbox), and whether it was let go without the server taking it.
  bool done(const std::string& order) const { return done_ && order == order_; }
  bool refused() const { return refused_; }
  Handover handover(const std::string& order) const { return !done(order) ? Handover::kKeep : refused_ ? Handover::kLetGo : Handover::kTaken; }

 private:
  std::string order_;
  std::int64_t next_ms_ = 0;
  int tries_ = 0;
  bool done_ = false, refused_ = false;
};

}  // namespace armor::solarhmi::service_delivery
