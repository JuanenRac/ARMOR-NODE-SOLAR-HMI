// ARMOR-NODE-SOLAR-HMI - the battery and inverter checker: the report of a check, as plain text in the language of the screen and as JSON for the file and the web access.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The text takes the words from a function (the table of core/screen_text.hpp on the screen, anything in a test); the numbers are always the measured ones with their limits.
#pragma once
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>

#include "json.hpp"
#include "tester_eval.hpp"
#include "tester_model.hpp"

namespace armor::solarhmi::tester {

using Words = std::function<std::string(const char* key)>;

namespace detail {
inline std::string number(double v, int decimals) {
  if (!known(v)) return "-";
  char text[40];
  std::snprintf(text, sizeof text, "%.*f", decimals, v);
  return text;
}
inline std::string line(const std::string& label, const std::string& value, const std::string& unit = "") { return label + ": " + value + (unit.empty() || value == "-" ? "" : " " + unit) + "\n"; }
inline const char* severity_key(Severity s) { return s == Severity::kFault ? "fault" : s == Severity::kAlarm ? "alarm" : s == Severity::kWarning ? "warning" : "info"; }
inline const char* level_key(Level l) { return l == Level::kBad ? "bad" : l == Level::kWarning ? "warning" : "info"; }

// "cell_low 2.45 V (limit 2.60)": the reason in words with its figures
inline std::string reason_line(const Reason& r, const Words& w) {
  std::string out = w((std::string("rs_") + r.key).c_str());
  if (r.key == "fault") {
    const std::size_t bar = r.detail.find(" | ");
    const std::string key = bar == std::string::npos ? r.detail : r.detail.substr(0, bar);
    out = w((std::string("ft_") + key).c_str());
    if (bar != std::string::npos) out += " (" + r.detail.substr(bar + 3) + ")";
  } else if (known(r.value)) {
    out += " " + number(r.value, std::fabs(r.value) < 10 ? 3 : 1);
    if (known(r.limit)) out += " / " + number(r.limit, std::fabs(r.limit) < 10 ? 3 : 1);
    if (!r.detail.empty()) out += " (" + r.detail + ")";
  } else if (!r.detail.empty()) {
    out += " (" + r.detail + ")";
  }
  return out;
}
inline void reasons_json(json::Writer& j, const Evaluation& e) {
  j.key("reasons").begin_array();
  for (const Reason& r : e.reasons) {
    j.begin_object().field("key", r.key.c_str()).field("level", level_key(r.level));
    if (known(r.value)) j.key("value").number(r.value, 4);
    if (known(r.limit)) j.key("limit").number(r.limit, 4);
    if (!r.detail.empty()) j.field("detail", r.detail);
    j.end_object();
  }
  j.end_array();
}
inline void faults_json(json::Writer& j, const std::vector<Fault>& faults, bool read) {
  j.key("faults_read").boolean(read).key("faults").begin_array();
  for (const Fault& f : faults) j.begin_object().field("key", f.key).field("severity", severity_key(f.severity)).field("raw", f.raw).end_object();
  j.end_array();
}
}  // namespace detail

inline std::string report_text(const BatteryReading& r, const Evaluation& e, const std::string& when, const Words& w) {
  std::string out = w("tester_title_battery") + "\n" + detail::line(w("rp_when"), when) + detail::line(w("rp_protocol"), r.protocol);
  out += detail::line(w("rp_verdict"), w(std::string(std::string("vd_") + verdict_key(e.verdict)).c_str()) + "  " + std::to_string(e.score) + "/100");
  out += detail::line(w("rp_model"), r.model.empty() ? "-" : r.model) + detail::line(w("rp_serial"), r.serial.empty() ? "-" : r.serial) + detail::line(w("rp_firmware"), r.firmware.empty() ? "-" : r.firmware);
  out += detail::line(w("voltage"), detail::number(r.pack_v, 2), "V") + detail::line(w("current"), detail::number(r.current_a, 1), "A");
  out += detail::line(w("soc"), r.soc_percent >= 0 ? std::to_string(r.soc_percent) : "-", "%") + detail::line(w("rp_soh"), r.soh_percent >= 0 ? std::to_string(r.soh_percent) : "-", "%");
  out += detail::line(w("rp_capacity"), detail::number(r.full_ah, 1) + " / " + detail::number(r.rated_ah, 1), "Ah") + detail::line(w("rp_cycles"), r.cycles >= 0 ? std::to_string(r.cycles) : "-");
  out += detail::line(w("rp_cells"), std::to_string(r.cells_v.size())) + detail::line(w("min"), detail::number(r.cell_min(), 3), "V") + detail::line(w("max"), detail::number(r.cell_max(), 3), "V");
  out += detail::line(w("temperature"), detail::number(r.temp_min(), 1) + " .. " + detail::number(r.temp_max(), 1), "C");
  out += "\n" + w("rp_reasons") + "\n";
  bool any = false;
  for (const Reason& reason : e.reasons) {
    if (reason.level == Level::kInfo && reason.key != "no_data" && reason.key != "faults_unknown") continue;
    out += std::string(reason.level == Level::kBad ? "  [!!] " : reason.level == Level::kWarning ? "  [!] " : "  [i] ") + detail::reason_line(reason, w) + "\n";
    any = true;
  }
  if (!any) out += "  " + w("rp_none") + "\n";
  if (!r.fault_log.empty()) out += "\n" + detail::line(w("rp_fault_log"), r.fault_log);
  return out;
}

inline std::string report_text(const InverterReading& r, const Evaluation& e, const std::string& when, const Words& w) {
  std::string out = w("tester_title_inverter") + "\n" + detail::line(w("rp_when"), when) + detail::line(w("rp_protocol"), r.protocol);
  out += detail::line(w("rp_verdict"), w(std::string(std::string("vd_") + verdict_key(e.verdict)).c_str()) + "  " + std::to_string(e.score) + "/100");
  out += detail::line(w("rp_model"), r.model.empty() ? "-" : r.model) + detail::line(w("rp_mode"), r.mode.empty() ? "-" : r.mode);
  out += detail::line(w("rp_grid"), detail::number(r.grid_v, 1) + " V  " + detail::number(r.grid_hz, 2) + " Hz") + detail::line(w("rp_output"), detail::number(r.out_v, 1) + " V  " + detail::number(r.out_w, 0) + " W");
  out += detail::line(w("rp_load"), detail::number(r.load_percent, 0), "%") + detail::line(w("rp_pv"), detail::number(r.pv_v, 1) + " V  " + detail::number(r.pv_w, 0) + " W");
  out += detail::line(w("rp_battery"), detail::number(r.battery_v, 2) + " V  " + detail::number(r.battery_a, 1) + " A") + detail::line(w("temperature"), detail::number(r.temp_c, 1), "C");
  out += "\n" + w("rp_reasons") + "\n";
  bool any = false;
  for (const Reason& reason : e.reasons) {
    if (reason.level == Level::kInfo && reason.key != "no_data" && reason.key != "faults_unknown") continue;
    out += std::string(reason.level == Level::kBad ? "  [!!] " : reason.level == Level::kWarning ? "  [!] " : "  [i] ") + detail::reason_line(reason, w) + "\n";
    any = true;
  }
  if (!any) out += "  " + w("rp_none") + "\n";
  return out;
}

inline std::string report_json(const BatteryReading& r, const Evaluation& e, const Thresholds& t, const std::string& when) {
  json::Writer j;
  j.begin_object().field("schema", 1).field("kind", "battery").field("when", when).field("protocol", r.protocol).field("verdict", verdict_key(e.verdict)).field("score", e.score);
  j.field("enough_data", e.enough_data).field("profile", t.profile);
  j.key("reading").begin_object().field("model", r.model).field("serial", r.serial).field("firmware", r.firmware).field("modules", r.modules);
  if (known(r.pack_v)) j.key("pack_v").number(r.pack_v, 3);
  if (known(r.current_a)) j.key("current_a").number(r.current_a, 2);
  j.field("soc_percent", r.soc_percent).field("soh_percent", r.soh_percent).field("cycles", r.cycles);
  j.key("remaining_ah").number(r.remaining_ah, 2).key("full_ah").number(r.full_ah, 2).key("rated_ah").number(r.rated_ah, 2);
  j.key("cells_v").begin_array();
  for (double v : r.cells_v) j.number(v, 3);
  j.end_array().key("temps_c").begin_array();
  for (double v : r.temps_c) j.number(v, 1);
  j.end_array();
  if (known(r.resistance_mohm)) j.key("resistance_mohm").number(r.resistance_mohm, 2);
  j.field("history_events", r.history_events).field("fault_log", r.fault_log).end_object();
  detail::reasons_json(j, e);
  detail::faults_json(j, r.faults, r.faults_read);
  j.end_object();
  return j.str();
}

inline std::string report_json(const InverterReading& r, const Evaluation& e, const Thresholds& t, const std::string& when) {
  json::Writer j;
  j.begin_object().field("schema", 1).field("kind", "inverter").field("when", when).field("protocol", r.protocol).field("verdict", verdict_key(e.verdict)).field("score", e.score);
  j.field("enough_data", e.enough_data).field("profile", t.profile);
  j.key("reading").begin_object().field("model", r.model).field("serial", r.serial).field("firmware", r.firmware).field("mode", r.mode);
  const std::pair<const char*, double> values[] = {{"grid_v", r.grid_v}, {"grid_hz", r.grid_hz}, {"out_v", r.out_v}, {"out_hz", r.out_hz}, {"out_w", r.out_w}, {"out_va", r.out_va},
                                                   {"load_percent", r.load_percent}, {"pv_v", r.pv_v}, {"pv_w", r.pv_w}, {"bus_v", r.bus_v}, {"battery_v", r.battery_v},
                                                   {"battery_a", r.battery_a}, {"temp_c", r.temp_c}};
  for (const auto& v : values) if (known(v.second)) j.key(v.first).number(v.second, 3);
  j.field("battery_percent", r.battery_percent).end_object();
  detail::reasons_json(j, e);
  detail::faults_json(j, r.faults, r.faults_read);
  j.end_object();
  return j.str();
}

}  // namespace armor::solarhmi::tester
