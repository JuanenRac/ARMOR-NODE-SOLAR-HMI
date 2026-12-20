// ARMOR-NODE-SOLAR-HMI - the summary, the batteries and the inverters of the web access: everything the screen holds of each equipment, already named in the language asked with the
// words of the screen (core/screen_text.hpp), so that the browser and the screen say the same. A figure the server did not give is "--" or has no row: nothing is made up.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <string>
#include <string_view>

#include "alarm_text.hpp"
#include "battery_code.hpp"
#include "json.hpp"
#include "screen_model.hpp"
#include "screen_text.hpp"
#include "solar_data.hpp"
#include "solar_view.hpp"

namespace armor::solarhmi::web {
namespace view {

struct Words {
  std::string_view language;
  std::string operator()(std::string_view key) const { return std::string(text::word(key, language)); }
};

inline const char* level_name(Level level) { return level >= Level::kAlarm ? "bad" : level == Level::kWarn ? "warn" : "ok"; }

inline void row(json::Writer& w, const std::string& name, const std::string& value) {
  if (value.empty() || value == "--") return;
  w.begin_array().string(name).string(value).end_array();
}

// The rows of everything else the server told (core/device_facts.hpp). A row with no value is the title of a section.
inline void facts(json::Writer& w, const Words& word, const Facts& list) {
  const auto said = [&word](const std::string& value) { return !value.empty() && value.front() == '@' ? word(value.substr(1)) : value; };
  w.key("facts").begin_array();
  for (const Fact& fact : list) {
    const std::string name = word(fact.word) + (fact.suffix.empty() ? std::string() : " " + said(fact.suffix));
    w.begin_array().string(name).string(said(fact.value)).end_array();
  }
  w.end_array();
}

// The chip of a module by its name, for its label: never the words older and newer. "" when it cannot be told.
inline std::string chip_label(const std::string& chip) {
  if (chip == "older") return "STM32F107";
  if (chip == "newer") return "N32G455VEL7";
  if (chip == "tm4c123") return "TM4C123BH6PZ";
  if (chip == "unknown") return "";
  return chip;
}

// What the label of a battery prints (panel/labels.js): the brand id of its maker for the code of the QR (core/battery_code.hpp), the maker, model, serial number, firmware and chip
// as they came, and where it answers: the console port of its node (0: not said) and its address in the stack (0: the stack itself).
inline void label(json::Writer& w, const Maker& maker, const std::string& model, const std::string& serial, const std::string& firmware, const std::string& chip, int port, int address) {
  w.key("label").begin_object().field("brand", battery_code::brand_id(maker.name)).field("maker", maker.name).field("model", model).field("serial", serial)
      .field("firmware", firmware).field("chip", chip_label(chip)).field("port", port).field("address", address).end_object();
}

inline void module(json::Writer& w, const Words& word, const Module& m, const Battery& battery, const Thresholds& limits) {
  const Level level = battery.stale ? Level::kWarn : module_level(m, limits);
  const std::optional<CellStats> stats = cell_stats(m.cells_v, m.cells_unread);
  w.begin_object().field("title", word("module") + " " + std::to_string(m.n)).field("level", level_name(level)).field("mark", word(mark_of(level).word));
  std::string note;
  if (!m.present) note = word(m.absent ? "module_silent" : "module_missing");
  w.field("note", note);
  w.key("rows").begin_array();
  row(w, word("soc"), format_percent(m.soc_percent));
  row(w, word("voltage"), format_value(m.voltage_v, 2, "V"));
  row(w, word("current"), format_value(m.current_a, 2, "A"));
  row(w, word("temperature"), format_value(m.temperature_c, 1, "\xC2\xB0" "C"));
  if (!m.sensors.empty()) {   // every sensor with what it measures, as the screen shows it
    for (const TemperatureSensor& sensor : m.sensors)
      row(w, word(sensor_key(sensor)) + (sensor.label.empty() ? "" : " " + sensor.label),
          format_value(sensor.c, 1, "\xC2\xB0" "C") + (!sensor.state.empty() && sensor.state != "Normal" ? " (" + sensor.state + ")" : std::string()));
    if (m.temperature_low_c && m.temperature_high_c) row(w, word("temp_range"), format_value(m.temperature_low_c, 1, "") + " / " + format_value(m.temperature_high_c, 1, "\xC2\xB0" "C"));
  } else {
    for (std::size_t i = 0; i < m.temperatures_c.size(); ++i) row(w, word("temperature") + " " + std::to_string(i + 1), format_value(m.temperatures_c[i], 1, "\xC2\xB0" "C"));
  }
  row(w, word("spread"), stats ? std::to_string(stats->delta_mv) + " mV" : std::string());
  row(w, word("health"), format_percent(m.health_percent));
  row(w, word("capacity"), format_value(m.capacity_ah, 1, "Ah"));
  row(w, word("capacity") + " (max)", format_value(m.full_capacity_ah, 1, "Ah"));
  row(w, word("cycles"), m.cycles ? format_number(*m.cycles, 0) : std::string());
  const std::string maker = maker_text(m.maker, word("deduced"));
  if (!maker.empty() || !m.model.empty()) row(w, word("x_identity"), maker + (!maker.empty() && !m.model.empty() ? " - " : "") + m.model);
  row(w, word("x_state"), m.state);
  for (const BatteryState& state : m.states) {
    const Level own = state_level(state);
    row(w, word(own == Level::kFault ? "bms_fault" : own == Level::kAlarm ? "bms_protect" : "bms_notice"),
        state.column + " " + state.word + (state.cell >= 0 ? " (" + word("cells") + " " + std::to_string(state.cell + 1) + ")" : std::string()));
  }
  std::string left;
  for (const std::string& name : m.left_out) left += (left.empty() ? "" : ", ") + name;
  row(w, word("left_out"), left);
  w.end_array();
  // each cell: number, voltage ("--": its electronics do not read it), level, balancing, poor health
  w.key("cells").begin_array();
  for (std::size_t c = 0; c < m.cells_v.size(); ++c) {
    const bool unread = is_unread(m.cells_unread, c);
    const Level own = unread ? Level::kFault : cell_level(m.cells_v[c], limits);
    const bool balancing = m.balancing_known && is_unread(m.cells_balancing, c);
    w.begin_object().field("n", static_cast<int>(c) + 1).field("v", unread ? std::string("--") : format_number(m.cells_v[c], 3) + " V").field("level", level_name(own))
        .field("balancing", balancing).field("poor", is_unread(m.soh_abnormal, c)).end_object();
  }
  w.end_array();
  w.key("counters").begin_array();
  for (const CounterLine& line : counter_lines(m.counters)) w.begin_object().field("name", line.label).field("value", format_number(line.value, 0)).field("raised", line.raised).end_object();
  w.end_array();
  facts(w, word, m.facts);
  label(w, m.maker.name.empty() ? stack_maker(battery) : m.maker, m.model.empty() ? battery.model : m.model, m.serial, m.firmware, m.chip, m.console_port, m.n);
  w.end_object();
}

inline void battery(json::Writer& w, const Words& word, const Battery& b, const Thresholds& limits) {
  const Level level = battery_level(b, limits);
  w.begin_object().field("title", b.node + " / " + b.device).field("node", b.node).field("device", b.device).field("level", level_name(level)).field("mark", word(mark_of(level).word));
  w.field("note", b.stale ? word("device_old") : b.alarm ? word("battery_alarm") : b.protecting ? word("bms_protect") : std::string());
  w.key("rows").begin_array();
  const std::string maker = maker_text(stack_maker(b), word("deduced"));
  if (!maker.empty() || !b.model.empty()) row(w, word("x_identity"), maker + (!maker.empty() && !b.model.empty() ? " - " : "") + b.model);
  row(w, word("x_state"), b.state);
  row(w, word("soc"), format_percent(b.soc_percent));
  row(w, word("voltage"), format_value(b.voltage_v, 2, "V"));
  row(w, word("current"), format_value(b.current_a, 2, "A"));
  row(w, word("battery_power"), format_power(b.power_w));
  row(w, word("capacity"), format_value(b.capacity_ah, 1, "Ah"));
  row(w, word("capacity") + " (max)", format_value(b.full_capacity_ah, 1, "Ah"));
  row(w, word("stored_energy"), format_value(b.energy_kwh, 2, "kWh"));
  row(w, word("stack_health"), format_percent(b.stack_health_percent));
  row(w, word("balancing"), b.balancing ? format_number(*b.balancing, 0) : std::string());
  for (const std::string& note : b.mix_notes) row(w, word("solar_mix"), word("mix_" + note));
  w.end_array();
  w.key("modules").begin_array();
  for (const Module& m : b.stack) module(w, word, m, b, limits);
  w.end_array();
  facts(w, word, b.facts);
  label(w, stack_maker(b), b.model, std::string(), std::string(), std::string(), 0, 0);
  w.end_object();
}

inline void inverter(json::Writer& w, const Words& word, const Inverter& i) {
  const Level level = !i.stale && i.mode == "fault" ? Level::kAlarm : i.stale || !i.warnings.empty() ? Level::kWarn : Level::kOk;
  w.begin_object().field("title", i.node + " / " + i.device).field("node", i.node).field("device", i.device).field("level", level_name(level)).field("mark", word(mark_of(level).word));
  w.field("note", i.stale ? word("device_old") : std::string());
  w.field("bypass", says_bypass(i) ? word("mode_bypass") : std::string());
  // what the summary shows of an inverter: its mode, its output, each panel input and where the house is fed from; "--" for what is not known
  const auto joined = [](const std::string& a, const std::string& b) { return a + " \xC2\xB7 " + b; };
  const auto line = [&w](const std::string& name, const std::string& value) { w.begin_array().string(name).string(value).end_array(); };
  w.key("brief").begin_array();
  line(word("x_mode"), i.stale ? std::string("--") : word(mode_key(shown_mode(i))));
  line(word("output"), joined(joined(format_value(ac_figure(i, i.out_v), 1, "V"), format_current(output_current(i))), format_value(ac_figure(i, i.out_hz), 2, "Hz")));
  line(word("pv") + (two_inputs(i) ? " 1" : ""), joined(format_value(i.pv_v, 1, "V"), format_value(i.pv_a, 1, "A")));
  if (two_inputs(i)) line(word("pv") + " 2", joined(format_value(i.pv2_v, 1, "V"), format_value(i.pv2_a, 1, "A")));
  line(word("solar_power"), format_power(i.pv_w));
  line(word("supply"), word(std::string("sup_") + supply_of(i)));
  w.end_array();
  w.key("rows").begin_array();
  const std::string maker = maker_text(i.maker, word("deduced"));
  row(w, word("x_identity"), maker);
  row(w, word("x_mode"), word(mode_key(shown_mode(i))));
  row(w, word("supply"), word(std::string("sup_") + supply_of(i)));
  row(w, word("x_output_priority"), i.output_priority.empty() ? std::string() : word("opri_" + i.output_priority));
  row(w, word("grid"), format_value(ac_figure(i, i.grid_v), 1, "V"));
  row(w, word("grid") + " (Hz)", format_value(ac_figure(i, i.grid_hz), 2, "Hz"));
  row(w, word("grid") + " (A)", format_value(i.grid_a, 1, "A"));
  row(w, word("grid") + " (W)", format_power(i.grid_w));
  if (i.grid_w && *i.grid_w < 0) row(w, word("grid"), word("grid_feeding"));
  row(w, word("output"), format_power(i.out_w));
  row(w, word("output") + " (A)", format_current(output_current(i)));
  row(w, word("output") + " (V)", format_value(ac_figure(i, i.out_v), 1, "V"));
  row(w, word("output") + " (Hz)", format_value(ac_figure(i, i.out_hz), 2, "Hz"));
  row(w, word("output") + " (VA)", format_value(i.out_va, 0, "VA"));
  row(w, word("load_percent"), format_percent(i.load_percent));
  row(w, word("solar_power"), format_power(i.pv_w));
  row(w, word("pv") + " (V)", format_value(i.pv_v, 1, "V"));
  row(w, word("pv") + " (A)", format_value(i.pv_a, 1, "A"));
  if (two_inputs(i)) {
    row(w, word("pv") + " 1 (W)", format_power(first_input_w(i)));
    row(w, word("pv") + " 2 (V)", format_value(i.pv2_v, 1, "V"));
    row(w, word("pv") + " 2 (A)", format_value(i.pv2_a, 1, "A"));
    row(w, word("pv") + " 2 (W)", format_power(i.pv2_w));
  }
  if (i.pv3_v) {
    row(w, word("pv") + " 3 (V)", format_value(i.pv3_v, 1, "V"));
    row(w, word("pv") + " 3 (A)", format_value(i.pv3_a, 1, "A"));
    row(w, word("pv") + " 3 (W)", format_power(i.pv3_w));
  }
  if (i.pv_a_calculated) row(w, word("pv") + " (A)", word("calculated"));
  row(w, word("battery_power") + " (V)", format_value(i.battery_v, 2, "V"));
  row(w, word("battery_power") + " (A)", format_value(i.battery_a, 1, "A"));
  row(w, word("battery_power") + " (W)", format_power(inverter_battery_w(i)));
  row(w, word("soc"), format_percent(i.battery_percent));
  row(w, word("heatsink"), format_value(i.heatsink_c, 0, "\xC2\xB0" "C"));
  row(w, word("solar_power") + " " + word("energy_today"), format_energy(i.pv_today_wh));
  row(w, word("solar_power") + " " + word("energy_total"), format_energy(i.pv_total_wh));
  row(w, word("load_power") + " " + word("energy_today"), format_energy(i.load_today_wh));
  row(w, word("load_power") + " " + word("energy_total"), format_energy(i.load_total_wh));
  std::string warnings;
  for (const std::string& warning : i.warnings) warnings += (warnings.empty() ? "" : ", ") + warning;
  row(w, word("warnings"), warnings.empty() ? word("none") : warnings);
  w.end_array();
  facts(w, word, i.facts);
  w.end_object();
}

}  // namespace view

// The whole view as the member "view" of an object being written: totals, alarms, batteries and inverters.
inline void solar_view(json::Writer& w, const Snapshot& snapshot, std::string_view language, const Thresholds& limits = Thresholds{}) {
  const view::Words word{text::effective_language(language)};
  w.key("view").begin_object();
  const Totals& t = snapshot.totals;
  w.key("totals").begin_array();
  view::row(w, word("solar_power"), format_power(t.pv_w));
  view::row(w, word("load_power"), format_power(t.load_w));
  view::row(w, word("battery_power"), format_power(t.battery_w));
  view::row(w, word("soc"), format_percent(t.soc_percent));
  view::row(w, word("stored_energy"), format_value(t.energy_kwh, 2, "kWh"));
  w.end_array();
  // the same totals as numbers, for the flow diagram of the web page (null when the server does not say it: an arrow is never drawn from a guess)
  auto figure = [&w](const char* name, const Reading& value) {
    w.key(name);
    if (value) w.number(*value);
    else w.null();
  };
  w.key("flow").begin_object();
  figure("pv_w", t.pv_w);
  figure("load_w", t.load_w);
  figure("battery_w", t.battery_w);
  figure("grid_w", t.grid_w);
  figure("soc", t.soc_percent);
  w.end_object();
  w.key("alarms").begin_array();
  for (const AlarmItem& item : alarms_of(snapshot, limits)) {
    std::string where = unit_of(item);
    if (item.module > 0) where += " - " + word("module") + " " + std::to_string(item.module);
    if (item.cell > 0) where += " - " + word("cell_one") + " " + std::to_string(item.cell);
    where += " - " + text::fill(word("alarm_node"), node_of(item));
    std::string detail = item.detail;
    if (!item.limit.empty()) detail += " (" + text::fill(word("alarm_limit"), item.limit) + ")";
    w.begin_object().field("level", view::level_name(item.level)).field("text", word(item.key)).field("where", where).field("detail", detail).end_object();
  }
  w.end_array();
  w.field("quiet", word("all_quiet")).field("empty", word("no_devices")).field("cells", word("cells")).field("counters", word("counters")).field("details", word("details"));
  w.key("batteries").begin_array();
  for (const Battery& b : snapshot.batteries) view::battery(w, word, b, limits);
  w.end_array();
  w.key("inverters").begin_array();
  for (const Inverter& i : snapshot.inverters) view::inverter(w, word, i);
  w.end_array();
  w.end_object();
}

// The language of "?lang=xx" of a request, "" when there is none.
inline std::string language_of(std::string_view uri) {
  const std::size_t at = uri.find("?lang=");
  return at == std::string_view::npos || uri.size() < at + 8 ? std::string() : std::string(uri.substr(at + 6, 2));
}

}  // namespace armor::solarhmi::web
