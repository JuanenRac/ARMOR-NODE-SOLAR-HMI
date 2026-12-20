// ARMOR-NODE-SOLAR-HMI - the battery and inverter checker: one check from start to verdict, over any port that can be asked for bytes.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The session owns the rules that make the checker safe: it does nothing until it is ARMED (the person has read the electrical warning), it sends only what the gate lets through, a
// request is waited for a bounded time and repeated a bounded number of times, and the whole check has a time limit. It touches no hardware: the port is a `Line` (the board's UARTs and
// CAN controller in main/tester_port.cpp, a simulated one in simulator/tester_sim.hpp) and the time comes in as an argument, so a test drives it step by step.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "tester_can.hpp"
#include "tester_choice.hpp"
#include "tester_drivers.hpp"
#include "tester_eval.hpp"
#include "tester_gate.hpp"
#include "tester_model.hpp"

namespace armor::solarhmi::tester {

// A port. Nothing here writes except `write`, which the session calls only with bytes the gate let through; CAN has no write at all.
class Line {
 public:
  virtual ~Line() = default;
  virtual bool open(Port port, int baud) = 0;
  virtual void close() = 0;
  virtual bool write(const std::uint8_t* data, std::size_t length) = 0;
  // Takes up to `max` bytes that have arrived (none when none have); never waits.
  virtual std::size_t read(std::uint8_t* out, std::size_t max) = 0;
  // The next frame heard on the CAN bus (listen only); false when there is none.
  virtual bool read_can(CanFrame&) { return false; }
  virtual void flush() = 0;
  // Before CAN is opened: whether the controller acknowledges the frames it hears (normal mode, still nothing to send). A port with no controller ignores it.
  virtual void confirm_can(bool) {}
};

struct SessionConfig {
  std::string protocol;                 // a key of kProtocols
  std::uint8_t address = 0;             // the Modbus slave or the Pylontech/Dyness battery asked; 0: the usual one of the reader (usual_address)
  std::uint32_t request_timeout_ms = 1500;   // 200 to 5000
  int retries = 2;                      // a failed cycle is tried again this many times (0 to 3)
  std::uint32_t total_timeout_ms = 60000;    // 5000 to 300000: the whole check
  std::uint32_t can_listen_ms = 8000;   // how long a CAN bus is listened to (2000 to 30000)
  int port = -1;                        // a Port the reader admits (tester_choice.hpp); -1: the usual one
  int baud = 0;                         // a speed the reader admits; 0: the usual one
};

enum class State : std::uint8_t { kIdle, kRunning, kDone, kFailed, kStopped };

inline SessionConfig clamped(SessionConfig c) {
  c.request_timeout_ms = std::min<std::uint32_t>(std::max<std::uint32_t>(c.request_timeout_ms, 200), 5000);
  c.retries = std::min(std::max(c.retries, 0), 3);
  c.total_timeout_ms = std::min<std::uint32_t>(std::max<std::uint32_t>(c.total_timeout_ms, 5000), 300000);
  c.can_listen_ms = std::min<std::uint32_t>(std::max<std::uint32_t>(c.can_listen_ms, 2000), 30000);
  return c;
}

class Session {
 public:
  static constexpr std::size_t kMostRx = 4096;

  // Reading needs the person's say: the switch of the settings and the warning acknowledged. Until then start() refuses.
  void arm(bool armed) { armed_ = armed; }
  bool armed() const { return armed_; }

  // Begins a check. False (and the reason in error()) when not armed, the protocol is unknown or its port does not exist on the board.
  bool start(Line& link, const SessionConfig& config, std::uint64_t now_ms) {
    state_ = State::kIdle;
    error_.clear();
    batteries_.clear();
    inverter_ = InverterReading();
    has_inverter_ = false;
    rx_.clear();
    can_ = PylontechCan();
    if (!armed_) return fail("not_armed");
    config_ = clamped(config);
    info_ = protocol(config_.protocol);
    if (info_ == nullptr) return fail("unknown_protocol");
    link_ = &link;
    // only what the reader admits is opened: anything else is refused before a port is touched
    const Port port = config_.port < 0 ? info_->port : static_cast<Port>(config_.port);
    const int baud = config_.baud == 0 ? info_->baud : config_.baud;
    if (!choice::admits_port(info_->key, port) || !choice::admits_speed(info_->key, baud)) return fail("port_unavailable");
    if (!link.open(port, baud)) return fail("port_unavailable");
    link.flush();
    started_ms_ = now_ms;
    attempts_ = 0;
    sent_ = 0;
    hold_ = false;
    if (info_->port == Port::kCan) {
      state_ = State::kRunning;
      deadline_ms_ = now_ms + config_.can_listen_ms;
      return true;
    }
    if (config_.address == 0) config_.address = usual_address(config_.protocol);
    driver_ = make_driver(config_.protocol, config_.address);
    if (!driver_) return fail("unknown_protocol");
    state_ = State::kRunning;
    return begin_cycle(now_ms);
  }

  // Called every few milliseconds by the task of the check. Reads what has arrived and moves on; ends the check when it is over.
  State step(std::uint64_t now_ms) {
    if (state_ != State::kRunning) return state_;
    if (now_ms - started_ms_ > config_.total_timeout_ms) { finish_failed("total_timeout"); return state_; }
    if (info_->port == Port::kCan) return step_can(now_ms);
    if (hold_ && now_ms >= hold_until_) {   // the request that had to wait for the pause between two commands
      hold_ = false;
      send(held_, now_ms);
    }
    std::uint8_t buffer[128];
    const std::size_t got = link_->read(buffer, sizeof buffer);
    for (std::size_t i = 0; i < got && state_ == State::kRunning; ++i) {
      if (rx_.size() < kMostRx) rx_.push_back(buffer[i]);
      std::vector<std::uint8_t> next;
      handle(driver_->feed(buffer[i], next), next, now_ms);
    }
    if (state_ == State::kRunning && now_ms >= deadline_ms_) {
      std::vector<std::uint8_t> next;
      handle(driver_->timeout(next), next, now_ms);
    }
    return state_;
  }

  // The person stops it (or the screen is left): the port is closed, nothing more is read.
  void stop() {
    if (state_ == State::kRunning) state_ = State::kStopped;
    if (link_ != nullptr) link_->close();
  }

  State state() const { return state_; }
  const std::string& error() const { return error_; }
  const char* asking() const { return driver_ ? driver_->command() : ""; }
  std::size_t requests_sent() const { return sent_; }
  int attempt() const { return attempts_; }
  const std::vector<BatteryReading>& batteries() const { return batteries_; }
  bool has_inverter() const { return has_inverter_; }
  const InverterReading& inverter() const { return inverter_; }
  const ProtocolInfo* info() const { return info_; }

  // What was heard on the line, for a capture of a unit that is not read well (hexadecimal, from the end of the cycle).
  const std::vector<std::uint8_t>& heard() const { return rx_; }

 private:
  bool fail(const char* why) {
    error_ = why;
    state_ = State::kFailed;
    return false;
  }
  void finish_failed(const char* why) {
    error_ = why;
    state_ = State::kFailed;
    link_->close();
  }

  bool send(const std::vector<std::uint8_t>& bytes, std::uint64_t now_ms) {
    if (bytes.empty()) return true;
    std::string why;
    if (!gate::allowed(config_.protocol, bytes.data(), bytes.size(), &why, has_address(config_.protocol) ? config_.address : -1)) { finish_failed("refused_by_gate"); return false; }
    if (!link_->write(bytes.data(), bytes.size())) { finish_failed("write_failed"); return false; }
    ++sent_;
    last_send_ms_ = now_ms;
    deadline_ms_ = now_ms + config_.request_timeout_ms;
    return true;
  }

  // The maker's manual of the Pylontech batteries asks for a pause of at least one second between two commands on the RS485: a request that comes sooner waits for it.
  std::uint32_t pause_ms() const { return (config_.protocol == "pylontech-rs485" || config_.protocol == "pylontech-system" || config_.protocol == "dyness") ? 1000 : 0; }
  bool send_or_hold(const std::vector<std::uint8_t>& bytes, std::uint64_t now_ms) {
    if (bytes.empty()) { deadline_ms_ = now_ms + config_.request_timeout_ms; return true; }
    const std::uint64_t ready = sent_ == 0 ? now_ms : last_send_ms_ + pause_ms();
    if (now_ms < ready) {
      held_ = bytes;
      hold_ = true;
      hold_until_ = ready;
      deadline_ms_ = ready + config_.request_timeout_ms;
      return true;
    }
    return send(bytes, now_ms);
  }

  bool begin_cycle(std::uint64_t now_ms) {
    rx_.clear();
    link_->flush();
    hold_ = false;
    const std::vector<std::uint8_t> first = driver_->begin();
    deadline_ms_ = now_ms + config_.request_timeout_ms;
    return send_or_hold(first, now_ms);
  }

  void handle(Rx result, const std::vector<std::uint8_t>& next, std::uint64_t now_ms) {
    switch (result) {
      case Rx::kMore: return;
      case Rx::kNext: send_or_hold(next, now_ms); return;
      case Rx::kDone: finish_done(); return;
      case Rx::kBad:
        if (attempts_ < config_.retries) {
          ++attempts_;
          begin_cycle(now_ms);
        } else {
          finish_failed(driver_->error()[0] != '\0' ? driver_->error() : "failed");
        }
        return;
    }
  }

  void finish_done() {
    const char* key = config_.protocol.c_str();
    if (driver_->inverter()) {
      inverter_ = inverter_from(driver_->out(), key);
      has_inverter_ = true;
    } else {
      batteries_ = batteries_from(driver_->out(), key, rx_);
    }
    link_->close();
    if (!has_inverter_ && batteries_.empty()) { error_ = "no_reading"; state_ = State::kFailed; return; }
    state_ = State::kDone;
  }

  State step_can(std::uint64_t now_ms) {
    CanFrame frame;
    for (int i = 0; i < 64 && link_->read_can(frame); ++i) can_.take(frame);
    const bool enough = can_.complete() && (can_.has_flags() || now_ms - started_ms_ >= 3000);
    if (enough || now_ms >= deadline_ms_) {
      link_->close();
      BatteryReading r = can_.reading();
      if (!r.valid) { error_ = "no_frames"; state_ = State::kFailed; return state_; }
      batteries_.assign(1, r);
      state_ = State::kDone;
    }
    return state_;
  }

  bool armed_ = false;
  State state_ = State::kIdle;
  std::string error_;
  SessionConfig config_;
  const ProtocolInfo* info_ = nullptr;
  Line* link_ = nullptr;
  std::unique_ptr<drivers::Driver> driver_;
  std::uint64_t started_ms_ = 0, deadline_ms_ = 0;
  int attempts_ = 0;
  std::size_t sent_ = 0;
  std::uint64_t last_send_ms_ = 0, hold_until_ = 0;
  bool hold_ = false;
  std::vector<std::uint8_t> held_;
  std::vector<std::uint8_t> rx_;
  PylontechCan can_;
  std::vector<BatteryReading> batteries_;
  InverterReading inverter_;
  bool has_inverter_ = false;
};

// The worst verdict of a list, for a stack of modules.
inline Verdict worst(const std::vector<Evaluation>& list) {
  Verdict v = Verdict::kGood;
  for (const Evaluation& e : list) if (static_cast<int>(e.verdict) > static_cast<int>(v)) v = e.verdict;
  return v;
}

}  // namespace armor::solarhmi::tester
