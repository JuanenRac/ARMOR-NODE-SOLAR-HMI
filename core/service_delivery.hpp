// ARMOR-NODE-SOLAR-HMI - handing the orders of the battery service mode kept by the screen to ARMOR-SERVER (POST /api/v1/panel/solar/service), one at a time and in their order. What each answer means: taken,
// to be tried again later (no answer, not signed in, too many, the server has a fault, the option off) or refused; an order that is still refused after many tries is let go so that it cannot hold the
// rest for ever. Pure: tested on a computer (tests/test_service_delivery.cpp).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstdint>
#include <string>

#include "json.hpp"

namespace armor::solarhmi::service_delivery {

constexpr const char* kPath = "/api/v1/panel/solar/service";
constexpr std::int64_t kRetryMs = 10000;   // between two tries of the same order (the node needs a moment to say where it is before the next step is taken)
constexpr int kTries = 30;                 // refusals before an order is let go (five minutes)

enum class Verdict { kTaken, kLater, kRefused };

constexpr std::int64_t kApprovalMs = 120000;   // how long a typed administrator name and PIN are kept

enum class Approval { kNone, kWrong, kLocked };

// How the typed name and PIN stand, for the screen.
struct ApprovalState {
  bool approved = false;
  Approval problem = Approval::kNone;
};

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
  // The name and PIN of an administrator typed on the screen, for the orders that retire or move a battery. Held in memory only, for kApprovalMs at most, and let go at the first answer that does not accept it,
  // so that a wrong PIN is never offered twice (the server locks an account after a few).
  void approve(const std::string& user, const std::string& pin, std::int64_t now_ms) {
    forget_approval();
    user_ = user;
    pin_ = pin;
    until_ms_ = now_ms + kApprovalMs;
    problem_ = Approval::kNone;
    next_ms_ = 0;
  }
  void forget_approval() {
    wipe(user_);
    wipe(pin_);
    until_ms_ = 0;
  }
  bool approved(std::int64_t now_ms) const { return !pin_.empty() && now_ms < until_ms_; }
  // Why the last name and PIN were let go, until another one is typed.
  Approval problem() const { return problem_; }
  // The order to send now, or "". An order that needs an administrator waits for a name and a PIN.
  std::string due(std::int64_t now_ms, bool needs_admin = false) const {
    return !order_.empty() && !done_ && now_ms >= next_ms_ && (!needs_admin || approved(now_ms)) ? order_ : std::string();
  }
  // What goes to the server for `order`: the order itself, with the name, the PIN and the confirmation when it needs an administrator. The order kept by the screen never holds them.
  std::string body(const std::string& order, bool needs_admin, std::int64_t now_ms) const {
    if (!needs_admin || !approved(now_ms) || order.size() < 2 || order.back() != '}') return order;
    json::Writer w;
    w.begin_object().field("admin_user", user_).field("admin_pin", pin_).field("confirm", true).end_object();
    return order.substr(0, order.size() - 1) + "," + w.str().substr(1);
  }
  // The answer to an order that was sent; one that is no longer the offered one is ignored.
  void answered(const std::string& sent, int status, const std::string& body, std::int64_t now_ms) {
    if (sent != order_ || done_) return;
    if (!pin_.empty() && (status == 403 || status == 429) && (says(body, "wrong_pin") || says(body, "pin_not_set") || says(body, "pin_locked"))) {
      problem_ = says(body, "pin_locked") ? Approval::kLocked : Approval::kWrong;
      forget_approval();
      next_ms_ = now_ms + kRetryMs;
      return;   // not counted: the order is fine, what was typed is not
    }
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
  static void wipe(std::string& secret) {
    volatile char* bytes = secret.empty() ? nullptr : &secret[0];
    for (std::size_t i = 0; i < secret.size(); ++i) bytes[i] = 0;
    secret.clear();
  }
  std::string order_, user_, pin_;
  std::int64_t until_ms_ = 0;
  Approval problem_ = Approval::kNone;
  std::int64_t next_ms_ = 0;
  int tries_ = 0;
  bool done_ = false, refused_ = false;
};

}  // namespace armor::solarhmi::service_delivery
