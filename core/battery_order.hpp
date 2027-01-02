// ARMOR-NODE-SOLAR-HMI - the two orders a wall screen sends: reset the counters of a battery or clear its stored errors, through the routes ARMOR-SERVER offers a panel (/api/v1/panel/solar/battery-ops).
// Two steps, each typed by the person with the serial number and the PIN of the panel account: arm, wait for the node to accept, execute, wait for what the node says. The server keeps
// every guard (its two switches, the account, the PIN, the closed list, the signature of the order and the audit); this only follows it and says honestly what is known.
// A request that may have changed the battery is never repeated, and an answer that did not come after the second step is "unknown", never "done" nor "not done".
// No hardware and no network here: main/link.cpp makes the requests this asks for. Not thread safe: the caller holds its own lock.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "json.hpp"
#include "server_link.hpp"

namespace armor::solarhmi::order {

constexpr const char* kOrdersPath = "/api/v1/panel/solar/battery-ops";
constexpr const char* kOperation = "clear_stats";   // resetting the statistics counters (the default)
constexpr const char* kClearFaults = "fault_clear";  // clearing the stored errors; nothing else can be asked from this file

// The operations a wall screen may ask for: the same closed list the server keeps for a panel.
inline bool op_ok(std::string_view op) { return op == kOperation || op == kClearFaults; }
constexpr std::int64_t kSendWithinMs = 30000;       // a step typed longer ago than this is not sent any more
constexpr std::int64_t kNodeAnswerMs = 70000;       // how long the node is given to accept the first step
constexpr std::int64_t kArmedForMs = 100000;        // how long the second step may be typed (the server gives a little more)
constexpr std::int64_t kFinalAnswerMs = 180000;     // how long the final word is waited for after the second step

enum class Phase {
  kIdle,
  kSendingArm,       // typed, not yet answered by the server
  kWaitingNode,      // the server took the first step; the node has not answered
  kArmed,            // the node accepted the first step; nothing has been changed
  kSendingExecute,   // the second step typed, not yet answered by the server
  kSent,             // the second step left; the final word has not come
  kFinished,
};

enum class Result {
  kNone,
  kDone,      // the node reports that it did it
  kPartial,   // the node reports that it did part of it
  kFailed,    // the node reports that it failed
  kRefused,   // the server or the node refused it
  kNotSent,   // the second step never left: the battery was not changed
  kUnknown,   // it may or may not have been carried out
};

struct View {
  Phase phase = Phase::kIdle;
  Result result = Result::kNone;
  std::string code;    // the reason as the server or the node names it, or one of this file's
  std::string node;
  int port = 0;
  std::string model;   // what the node says answers on that port, once armed
  std::string op = kOperation;   // what is asked: kOperation or kClearFaults
  std::uint32_t revision = 0;   // goes up with every change, so that the screen knows when to draw again
};

// The word the history keeps for how an order ended.
inline const char* result_word(Result result) {
  switch (result) {
    case Result::kDone: return "done";
    case Result::kPartial: return "partial";
    case Result::kFailed: return "failed";
    case Result::kRefused: return "refused";
    case Result::kNotSent: return "not_sent";
    default: return "unknown";
  }
}

// An order that ended, as the history wants it (taken with take_ended). The serial number is only its last characters.
struct Ended {
  std::string op, node, serial_tail, result, code;
  int port = 0;
};

struct Job {
  enum class Kind { kNone, kArm, kExecute, kLook };
  Kind kind = Kind::kNone;
  std::string path, body;   // kArm and kExecute are POSTs with `body`; kLook is a GET
  std::uint32_t number = 0;
};

// Overwrites a secret before it is let go.
inline void wipe(std::string& secret) {
  volatile char* bytes = secret.empty() ? nullptr : &secret[0];
  for (std::size_t i = 0; i < secret.size(); ++i) bytes[i] = 0;
  secret.clear();
}

inline bool node_ok(const std::string& node) { return history_name_ok(node, 64); }
inline bool port_ok(int port) { return port >= 1 && port <= 10; }
inline bool serial_ok(std::string_view serial) {
  if (serial.empty() || serial.size() > 24) return false;
  for (const char c : serial)
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_')) return false;
  return true;
}
inline bool pin_ok(std::string_view pin) {
  if (pin.size() < 4 || pin.size() > 10) return false;   // the server takes 4 to 10 digits
  for (const char c : pin)
    if (c < '0' || c > '9') return false;
  return true;
}
inline bool id_ok(std::string_view id) {
  if (id.size() < 8 || id.size() > 32) return false;
  for (const char c : id)
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))) return false;
  return true;
}

class BatteryOrder {
 public:
  const View& view() const { return view_; }
  // Whether a new order may be typed (none is on its way).
  bool free() const { return view_.phase == Phase::kIdle || view_.phase == Phase::kFinished; }

  // The first step, as the person typed it. False: something is on its way already, or a value cannot be sent.
  bool start(const std::string& node, int port, const std::string& serial, const std::string& pin, std::int64_t now_ms, const std::string& op = kOperation) {
    if (!free() || !node_ok(node) || !port_ok(port) || !serial_ok(serial) || !pin_ok(pin) || !op_ok(op)) return false;
    const std::uint32_t revision = view_.revision;
    view_ = View{};
    view_.revision = revision;
    view_.node = node;
    view_.port = port;
    view_.op = op;
    id_.clear();
    doubt_.clear();
    keep(serial, pin);
    serial_tail_ = serial.size() > 4 ? serial.substr(serial.size() - 4) : serial;
    enter(Phase::kSendingArm, now_ms);
    return true;
  }

  // The second step, with the serial number and the PIN typed again.
  bool execute(const std::string& serial, const std::string& pin, std::int64_t now_ms) {
    if (view_.phase != Phase::kArmed || !serial_ok(serial) || !pin_ok(pin) || now_ms - since_ms_ > kArmedForMs) return false;
    keep(serial, pin);
    enter(Phase::kSendingExecute, now_ms);
    return true;
  }

  // The person leaves: before the second step the order is dropped here (the server lets it expire and nothing is changed); a finished one is forgotten. After the second step it cannot
  // be taken back, so it is followed to its end.
  void dismiss() {
    if (view_.phase == Phase::kSendingExecute || view_.phase == Phase::kSent || view_.phase == Phase::kIdle) return;
    if (view_.phase != Phase::kFinished) note_ended(Result::kNotSent, "dismissed");   // an order dropped before it left is in the history too
    forget_secrets();
    ++number_;   // an answer still on its way is for nobody
    out_ = false;
    const std::uint32_t revision = view_.revision + 1;
    view_ = View{};
    view_.revision = revision;
  }

  // The orders that ended since the last call, oldest first, for the history; the caller writes them down.
  std::vector<Ended> take_ended() {
    std::vector<Ended> out;
    out.swap(ended_);
    return out;
  }

  // What to ask the server now, if anything. `allowed`: the switch of this screen is still on, asked again before each step leaves. One job at a time: `answered` ends it.
  Job next(std::int64_t now_ms, bool allowed) {
    Job job;
    if (out_) return job;
    const std::int64_t age = now_ms - since_ms_;
    switch (view_.phase) {
      case Phase::kSendingArm:
      case Phase::kSendingExecute: {
        const bool arm = view_.phase == Phase::kSendingArm;
        if (!allowed) {
          finish(Result::kNotSent, "switch_off");
          return job;
        }
        if (age > kSendWithinMs) {
          finish(Result::kNotSent, "too_late");
          return job;
        }
        json::Writer w;
        w.begin_object();
        if (arm) w.field("node", view_.node).field("port", view_.port).field("op", view_.op);
        w.field("serial", serial_).field("pin", pin_).end_object();
        job.kind = arm ? Job::Kind::kArm : Job::Kind::kExecute;
        job.path = arm ? std::string(kOrdersPath) : std::string(kOrdersPath) + "/" + id_ + "/execute";
        job.body = w.str();
        forget_secrets();   // they leave once
        break;
      }
      case Phase::kWaitingNode:
        if (age > kNodeAnswerMs) {
          finish(Result::kNotSent, "no_node_answer");
          return job;
        }
        job.kind = Job::Kind::kLook;
        job.path = std::string(kOrdersPath) + "/" + id_;
        break;
      case Phase::kArmed:
        if (age > kArmedForMs) finish(Result::kNotSent, "expired");
        return job;
      case Phase::kSent:
        if (age > kFinalAnswerMs) {
          finish(Result::kUnknown, doubt_.empty() ? "no_final_answer" : doubt_);
          return job;
        }
        job.kind = Job::Kind::kLook;
        job.path = std::string(kOrdersPath) + "/" + id_;
        break;
      default: return job;
    }
    job.number = ++number_;
    out_ = true;
    return job;
  }

  // What came back for a job (status 0: nothing came back).
  void answered(const Job& job, const HttpAnswer& answer, std::int64_t now_ms) {
    if (job.kind == Job::Kind::kNone || job.number != number_ || !out_) return;
    out_ = false;
    if (job.kind == Job::Kind::kArm) armed_answer(answer, now_ms);
    else if (job.kind == Job::Kind::kExecute) execute_answer(answer, now_ms);
    else look_answer(answer, now_ms);
  }

 private:
  struct Shown {
    std::string id, node, op, stage, outcome, code, refusal, model;
    int port = 0;
  };

  static bool read(const std::string& body, Shown& out) {
    json::Value document;
    if (!json::parse(body, document) || !document.is_object()) return false;
    out.id = document.string_or("id", "");
    out.node = document.string_or("node", "");
    out.op = document.string_or("op", "");
    out.stage = document.string_or("stage", "");
    out.outcome = document.string_or("outcome", "");
    out.code = short_code(document.string_or("code", ""));
    out.refusal = short_code(document.string_or("refusal", ""));
    out.port = static_cast<int>(document.integer_or("port", 0, 0, 10));
    const json::Value* battery = document.get("battery");
    if (battery != nullptr) out.model = battery->string_or("model", "").substr(0, 32);
    return id_ok(out.id) && !out.stage.empty();
  }

  // A reason is shown on the glass: only a short word of the kind the server writes is kept.
  static std::string short_code(const std::string& text) {
    if (text.size() > 48 || text == "none") return "";
    for (const char c : text)
      if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return "";
    return text;
  }

  static std::string code_of(const HttpAnswer& answer) {
    json::Value document;
    std::string code;
    if (json::parse(answer.body, document) && document.is_object()) code = short_code(document.string_or("code", ""));
    if (!code.empty()) return code;
    if (answer.status == 0) return "no_answer";
    if (answer.status == 401) return "sign_in";
    return "http_" + std::to_string(answer.status);
  }

  // A 4xx is a server that says no and has done nothing (408: it gave up waiting, which says nothing); the server's own 503 for a broker that is not there is a no as well.
  static bool is_refusal(const HttpAnswer& answer) {
    if (answer.status >= 400 && answer.status < 500 && answer.status != 408) return true;
    return answer.status == 503 && code_of(answer) == "mqtt_unavailable";
  }

  bool same_order(const Shown& shown) const { return shown.op == view_.op && shown.node == view_.node && shown.port == view_.port; }

  void armed_answer(const HttpAnswer& answer, std::int64_t now_ms) {
    if (is_refusal(answer)) return finish(Result::kRefused, code_of(answer));
    Shown shown;
    if (answer.status != 202) return finish(Result::kNotSent, code_of(answer));   // without the second step the battery is not touched
    if (!read(answer.body, shown) || !same_order(shown)) return finish(Result::kNotSent, "bad_answer");
    id_ = shown.id;
    enter(Phase::kWaitingNode, now_ms);
  }

  void execute_answer(const HttpAnswer& answer, std::int64_t now_ms) {
    if (is_refusal(answer)) return finish(Result::kRefused, code_of(answer));
    // taken, or no clear word about it: either way it is followed, and never sent again
    doubt_ = answer.status == 202 ? std::string() : code_of(answer);
    enter(Phase::kSent, now_ms);
  }

  void look_answer(const HttpAnswer& answer, std::int64_t now_ms) {
    const bool after = view_.phase == Phase::kSent;
    if (answer.status == 404) return finish(after ? Result::kUnknown : Result::kNotSent, "unknown_operation");
    Shown shown;
    if (answer.status != 200 || !read(answer.body, shown) || shown.id != id_ || !same_order(shown)) return;   // asked again until the time runs out
    const std::string reason = !shown.refusal.empty() ? shown.refusal : shown.code;
    if (shown.stage == "arming") return;
    if (shown.stage == "armed") {
      if (after) return;   // the second step has not been seen yet
      view_.model = shown.model;
      return enter(Phase::kArmed, now_ms);
    }
    if (shown.stage == "starting" || shown.stage == "running") {
      if (!after) finish(Result::kUnknown, "unexpected_stage");
      return;
    }
    if (shown.stage == "rejected") return finish(Result::kRefused, reason);
    if (shown.stage == "expired" || shown.stage == "withdrawn") return finish(Result::kNotSent, shown.stage);   // an order that was never executed
    if (shown.stage == "lost") return finish(after ? Result::kUnknown : Result::kNotSent, reason.empty() ? std::string("lost") : reason);
    if (shown.stage == "done" && after) {
      if (shown.outcome == "ok") return finish(Result::kDone, "");
      if (shown.outcome == "partial") return finish(Result::kPartial, reason);
      if (shown.outcome == "failed" || shown.outcome == "retry") return finish(Result::kFailed, reason);
      if (shown.outcome == "rejected") return finish(Result::kRefused, reason);
    }
    finish(Result::kUnknown, "unexpected_stage");
  }

  void keep(const std::string& serial, const std::string& pin) {
    serial_ = serial;
    pin_ = pin;
  }
  void forget_secrets() {
    wipe(serial_);
    wipe(pin_);
  }
  void enter(Phase phase, std::int64_t now_ms) {
    view_.phase = phase;
    since_ms_ = now_ms;
    ++view_.revision;
  }
  void note_ended(Result result, const std::string& code) {
    if (ended_.size() >= 8) ended_.erase(ended_.begin());
    ended_.push_back(Ended{view_.op, view_.node, serial_tail_, result_word(result), code, view_.port});
  }
  void finish(Result result, const std::string& code) {
    note_ended(result, code);
    forget_secrets();
    view_.phase = Phase::kFinished;
    view_.result = result;
    view_.code = code;
    ++view_.revision;
  }

  View view_;
  std::string id_, serial_, pin_, doubt_, serial_tail_;
  std::vector<Ended> ended_;
  std::int64_t since_ms_ = 0;
  std::uint32_t number_ = 0;
  bool out_ = false;
};

// The word of the screen for where the order stands.
inline const char* status_key(const View& view) {
  switch (view.phase) {
    case Phase::kSendingArm:
    case Phase::kSendingExecute: return "order_sending";
    case Phase::kWaitingNode: return "order_waiting_node";
    case Phase::kArmed: return "order_armed";
    case Phase::kSent: return "order_sent";
    case Phase::kFinished:
      switch (view.result) {
        case Result::kDone: return "order_done";
        case Result::kPartial: return "order_partial";
        case Result::kFailed: return "order_failed";
        case Result::kRefused: return "order_refused";
        case Result::kNotSent: return "order_not_sent";
        default: return "order_unknown";
      }
    default: return "order_not_sent";
  }
}

}  // namespace armor::solarhmi::order
