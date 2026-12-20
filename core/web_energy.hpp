// ARMOR-NODE-SOLAR-HMI - what the clock view and the moving marks of the web access are drawn from: the same rules as the screen (core/flow_model.hpp), so a mark
// moves in a browser only when it would move on the glass. A period of 0 is a mark that stands still. No hardware.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <string>
#include <string_view>

#include "flow_model.hpp"
#include "json.hpp"
#include "screen_model.hpp"
#include "screen_text.hpp"
#include "solar_data.hpp"
#include "solar_view.hpp"

namespace armor::solarhmi::web {
namespace energy {

// The colour class of a mode, as the screen tells it apart: bad, warn, accent, ok or soft.
inline const char* mode_tint(const std::string& mode) {
  if (mode == "fault") return "bad";
  if (mode == "bypass") return "warn";
  if (mode == "battery" || mode == "battery_test") return "accent";
  if (mode == "line" || mode == "charging" || mode == "hybrid") return "ok";
  return "soft";
}

inline const char* direction(const flow::Flow& flow) {
  return flow.direction == flow::Direction::kForward ? "forward" : flow.direction == flow::Direction::kBackward ? "backward" : "";
}

// The member `name`: what is read, which way it moves and the time a mark takes to go along.
inline void movement(json::Writer& w, const char* name, const flow::Flow& flow, const std::string& value) {
  w.key(name).begin_object().field("value", value).field("dir", direction(flow)).field("ms", static_cast<int>(flow.period_ms)).end_object();
}

}  // namespace energy

// The member "energy" of an object being written. `animate` is the setting `screen.animations`: off, the marks are the same and stand still.
inline void energy_view(json::Writer& w, const Snapshot& snapshot, Link link, std::string_view language, const Thresholds& limits = Thresholds{}, bool animate = true) {
  const std::string_view lang = text::effective_language(language);
  const auto word = [lang](std::string_view key) { return std::string(text::word(key, lang)); };
  const flow::Plant plant = flow::plant_of(snapshot, link);
  const Totals& totals = snapshot.totals;
  w.key("energy").begin_object().field("animate", animate).field("live", plant.live);
  energy::movement(w, "panels", plant.panels, format_power(totals.pv_w));
  energy::movement(w, "home", plant.home, format_power(totals.load_w));
  energy::movement(w, "battery", plant.battery, totals.battery_w ? format_power(totals.battery_w) : std::string("--"));
  w.field("battery_word", word(flow_key(totals.battery_w))).field("soc", format_percent(totals.soc_percent));
  w.field("soc_percent", totals.soc_percent ? static_cast<int>(*totals.soc_percent + 0.5) : -1).field("soc_low", totals.soc_percent && *totals.soc_percent < limits.soc_low_percent);
  w.field("grid", plant.grid_volts ? format_value(plant.grid_volts, 0, "V") + (plant.grid_hz ? "  " + format_value(plant.grid_hz, 1, "Hz") : std::string()) : std::string("--"));
  w.field("grid_present", flow::grid_present(plant));
  // the box of the inverter and the clock: the one that says it is in bypass, or else the first one whose reading is not old
  const Inverter* told = nullptr;
  for (const Inverter& inverter : snapshot.inverters)
    if (!inverter.stale && (told == nullptr || (says_bypass(inverter) && !says_bypass(*told)))) told = &inverter;
  const bool bypass = plant.live && told != nullptr && says_bypass(*told);
  w.field("mode", !plant.live ? word("old_data") : told != nullptr ? word(mode_key(shown_mode(*told))) : std::string("--"));
  w.field("mode_tint", !plant.live ? "warn" : told != nullptr ? energy::mode_tint(shown_mode(*told)) : "soft");
  w.field("bypass", bypass).field("bypass_word", word("mode_bypass"));
  w.field("supply", plant.live && told != nullptr && !bypass ? word(std::string("sup_") + supply_of(*told)) : std::string());
  w.key("words").begin_object().field("panels", word("solar_power")).field("home", word("load_power")).field("grid", word("grid")).field("batteries", word("nav_batteries"))
      .field("inverters", word("nav_inverters")).end_object();
  w.key("inverters").begin_array();
  for (const Inverter& i : snapshot.inverters) {
    const std::string& mode = shown_mode(i);
    const bool working = !i.stale && mode != "fault" && i.out_w && *i.out_w > flow::kStillWatts;
    const auto glow = [&i](const Reading& amps) {
      const flow::Flow power = flow::of_current(amps, !i.stale, flow::kModuleFullAmps);
      return power.direction == flow::Direction::kForward ? static_cast<int>(power.period_ms) : 0;
    };
    w.begin_object().field("tint", i.stale ? "warn" : energy::mode_tint(mode)).field("working", working)
        .field("halo", !i.stale && mode == "fault" ? "fault" : says_bypass(i) ? "bypass" : "").field("pv1_ms", glow(i.pv_a)).field("pv2_ms", two_inputs(i) ? glow(i.pv2_a) : 0).end_object();
  }
  w.end_array();
  w.key("batteries").begin_array();
  for (const Battery& b : snapshot.batteries) {
    const bool fresh = !b.stale && link == Link::kOnline;
    const flow::Flow motion = b.current_a ? flow::of_current(b.current_a, fresh, flow::kBankFullAmps) : flow::of(b.power_w, fresh);
    w.begin_object().field("soc_percent", b.soc_percent ? static_cast<int>(*b.soc_percent + 0.5) : -1).field("dir", energy::direction(motion)).field("ms", static_cast<int>(motion.period_ms)).end_object();
  }
  w.end_array();
  w.end_object();
}

}  // namespace armor::solarhmi::web
