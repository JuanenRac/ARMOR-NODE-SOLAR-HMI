// ARMOR-NODE-SOLAR-HMI - silencing a battery notice from the screen, or letting it alert again (POST /api/v1/panel/solar/notices/silence of ARMOR-SERVER). Only the announcements of the
// server change: the alarm is still raised, kept and shown. The screen offers it only with its setting `alerts.silence` on (off by default), asks first, and takes the PIN of the panel
// account each time; the server checks that PIN and its own switch. The order is sent once and the PIN is wiped as soon as it has left. Pure: tests/test_notice_silence.cpp.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <string>
#include <string_view>

#include "json.hpp"
#include "server_link.hpp"

namespace armor::solarhmi::silence {

constexpr const char* kPath = "/api/v1/panel/solar/notices/silence";

enum class Stage { kIdle, kQueued, kSending, kDone, kFailed };

struct View {
  Stage stage = Stage::kIdle;
  std::string id;           // "node/device" or "node/device/module"
  bool silenced = true;     // what was asked
  std::string code;         // the server's code when it failed, "" when nothing answered
};

struct Job {
  std::string body;         // "" when there is nothing to send
};

// The id the server's battery notices take: "node/device", with "/module" when the notice is about one module; "" when the equipment is not of that shape.
inline std::string id_of(std::string_view equipment, int module) {
  const std::size_t slash = equipment.find('/');
  if (slash == std::string_view::npos || equipment.find('/', slash + 1) != std::string_view::npos) return "";
  const std::string node(equipment.substr(0, slash)), device(equipment.substr(slash + 1));
  if (!safe_name(node) || !safe_name(device) || module < 0 || module > 32) return "";
  return module > 0 ? std::string(equipment) + "/" + std::to_string(module) : std::string(equipment);
}

inline bool pin_ok(std::string_view pin) {
  if (pin.size() < 4 || pin.size() > 10) return false;
  for (const char c : pin)
    if (c < '0' || c > '9') return false;
  return true;
}

inline void wipe(std::string& secret) {
  for (char& c : secret) c = 0;
  secret.clear();
}

class Queue {
 public:
  // False when nothing may leave: the switch of the screen is off, one is on its way, or a value is wrong.
  bool start(const std::string& id, bool silenced, const std::string& pin, bool allowed) {
    if (!allowed || busy() || id.empty() || !pin_ok(pin)) return false;
    view_ = View{Stage::kQueued, id, silenced, ""};
    pin_ = pin;
    return true;
  }
  bool busy() const { return view_.stage == Stage::kQueued || view_.stage == Stage::kSending; }
  // The order to send now, given out once. The switch is asked again: turned off meanwhile, nothing leaves.
  Job take(bool allowed) {
    Job job;
    if (view_.stage != Stage::kQueued) return job;
    if (!allowed) {
      wipe(pin_);
      view_ = View{};
      return job;
    }
    json::Writer out;
    out.begin_object().field("id", view_.id).field("silenced", view_.silenced).field("pin", pin_).end_object();
    job.body = out.str();
    wipe(pin_);
    view_.stage = Stage::kSending;
    return job;
  }
  void answered(const HttpAnswer& answer) {
    if (view_.stage != Stage::kSending) return;
    if (answer.status == 200) {
      view_.stage = Stage::kDone;
      return;
    }
    view_.stage = Stage::kFailed;
    view_.code.clear();
    json::Value document;
    if (answer.body.size() <= 4096 && json::parse(answer.body, document) && document.is_object()) view_.code = document.string_or("code", "");
    if (view_.code.empty() && answer.status == 404) view_.code = "panel_silence_disabled";   // a server without the route
  }
  void dismiss() {
    if (!busy()) view_ = View{};
  }
  const View& view() const { return view_; }

 private:
  View view_;
  std::string pin_;
};

// The words of how it stands (core/screen_text.hpp); "" while there is nothing to say.
inline const char* status_key(const View& view) {
  if (view.stage == Stage::kIdle) return "";
  if (view.stage == Stage::kQueued || view.stage == Stage::kSending) return "silence_sending";
  if (view.stage == Stage::kDone) return view.silenced ? "silence_done" : "silence_undone";
  if (view.code == "wrong_pin") return "silence_wrong_pin";
  if (view.code == "pin_locked") return "silence_locked";
  if (view.code == "pin_not_set") return "silence_no_pin";
  if (view.code == "panel_silence_disabled" || view.code == "panel_local_only" || view.code == "panel_account_only") return "silence_server_off";
  return "silence_failed";
}

}  // namespace armor::solarhmi::silence
