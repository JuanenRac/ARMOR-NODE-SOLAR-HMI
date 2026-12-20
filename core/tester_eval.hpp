// ARMOR-NODE-SOLAR-HMI - the battery and inverter checker: the thresholds (a settings file, never the code) and the evaluation that gives a verdict, a mark and the list of reasons.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Verdict: GOOD, DOUBTFUL or BAD. Every reason carries the value measured and the limit it was held against. The marks are an engineering aid, not a guarantee: the same figures
// say different things for different chemistries and loads, so the thresholds are a file that a person can change (`checker.json`, written with the defaults the first time).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "json.hpp"
#include "tester_model.hpp"

namespace armor::solarhmi::tester {

enum class Verdict : std::uint8_t { kGood, kDoubtful, kBad };

inline const char* verdict_key(Verdict v) { return v == Verdict::kGood ? "good" : v == Verdict::kDoubtful ? "doubtful" : "bad"; }

struct Thresholds {
  // "lfp" (lithium iron phosphate), "nmc" (the other lithium-ion), "lto" (lithium titanate) or "lead" (lead-acid, judged by its total voltage only): the cell limits and the life
  // of a chemistry; "auto" picks lfp or nmc by the highest cell read
  std::string profile = "lfp";
  // the nominal voltage of the system: 12, 24 or 48; 0 works it out from the reading. It sets how many cells a pack whose cells are not read has, and what the battery
  // voltage an inverter reads is held against (the bat_v_* limits are written for 48 V and scaled)
  double nominal_v = 0;
  // battery: cells
  double cell_low_warn_v = 2.90, cell_low_bad_v = 2.60, cell_high_warn_v = 3.60, cell_high_bad_v = 3.70;
  double spread_warn_v = 0.050, spread_bad_v = 0.150;        // highest minus lowest cell
  double spread_relax_current_a = 20, spread_relax_factor = 2;   // above this current the spread limits are multiplied (the cells sag unevenly under load)
  // battery: health and life
  double soh_warn_percent = 80, soh_bad_percent = 65;
  double capacity_warn_ratio = 0.85, capacity_bad_ratio = 0.70;   // the full capacity the battery has learned over the nominal one
  double cycles_warn = 3000, cycles_bad = 6000;
  double history_warn = 10, history_bad = 100;                     // protections and errors the battery counted in its life
  // battery: temperatures
  double temp_high_warn_c = 45, temp_high_bad_c = 55, temp_low_warn_c = 5, temp_low_bad_c = -5;
  double temp_spread_warn_c = 8, temp_spread_bad_c = 15;
  double mos_temp_warn_c = 80, mos_temp_bad_c = 100;
  // battery: resistance, per cell and for a 100 Ah cell (it is scaled by the capacity), from two readings with a current step of at least resistance_min_step_a
  double resistance_warn_mohm = 1.5, resistance_bad_mohm = 3.0, resistance_min_step_a = 10;
  // marks
  double score_good = 80, score_bad = 50;                          // a score below `score_good` is doubtful, below `score_bad` is bad
  // inverter
  double grid_v_warn_low = 207, grid_v_bad_low = 184, grid_v_warn_high = 253, grid_v_bad_high = 264;
  double grid_hz_warn_low = 49.0, grid_hz_bad_low = 47.5, grid_hz_warn_high = 51.0, grid_hz_bad_high = 52.5;
  double out_v_warn_pct = 6, out_v_bad_pct = 10, out_v_nominal = 230;   // the output against its nominal voltage
  double load_warn_percent = 80, load_bad_percent = 95;
  double bat_v_low_warn = 46.0, bat_v_low_bad = 44.0, bat_v_high_warn = 59.0, bat_v_high_bad = 62.0;   // for a 48 V system
  double inv_temp_warn_c = 70, inv_temp_bad_c = 85;
};

struct ThresholdParam {
  const char* name;
  double Thresholds::*member;
  double lowest, highest;
};

// every key of the settings file with the range it may take; a value outside it is refused (the default stays)
constexpr ThresholdParam kThresholdParams[] = {
    {"cell_low_warn_v", &Thresholds::cell_low_warn_v, 1.0, 4.5}, {"cell_low_bad_v", &Thresholds::cell_low_bad_v, 0.5, 4.5}, {"cell_high_warn_v", &Thresholds::cell_high_warn_v, 2.0, 5.0},
    {"cell_high_bad_v", &Thresholds::cell_high_bad_v, 2.0, 5.0}, {"spread_warn_v", &Thresholds::spread_warn_v, 0.001, 2.0}, {"spread_bad_v", &Thresholds::spread_bad_v, 0.001, 3.0},
    {"spread_relax_current_a", &Thresholds::spread_relax_current_a, 0, 2000}, {"spread_relax_factor", &Thresholds::spread_relax_factor, 1, 10},
    {"soh_warn_percent", &Thresholds::soh_warn_percent, 1, 100}, {"soh_bad_percent", &Thresholds::soh_bad_percent, 1, 100},
    {"capacity_warn_ratio", &Thresholds::capacity_warn_ratio, 0.05, 1.5}, {"capacity_bad_ratio", &Thresholds::capacity_bad_ratio, 0.05, 1.5},
    {"cycles_warn", &Thresholds::cycles_warn, 1, 100000}, {"cycles_bad", &Thresholds::cycles_bad, 1, 100000}, {"history_warn", &Thresholds::history_warn, 1, 1000000},
    {"history_bad", &Thresholds::history_bad, 1, 1000000}, {"temp_high_warn_c", &Thresholds::temp_high_warn_c, -40, 150}, {"temp_high_bad_c", &Thresholds::temp_high_bad_c, -40, 150},
    {"temp_low_warn_c", &Thresholds::temp_low_warn_c, -60, 60}, {"temp_low_bad_c", &Thresholds::temp_low_bad_c, -60, 60}, {"temp_spread_warn_c", &Thresholds::temp_spread_warn_c, 1, 100},
    {"temp_spread_bad_c", &Thresholds::temp_spread_bad_c, 1, 100}, {"mos_temp_warn_c", &Thresholds::mos_temp_warn_c, 20, 200}, {"mos_temp_bad_c", &Thresholds::mos_temp_bad_c, 20, 200},
    {"resistance_warn_mohm", &Thresholds::resistance_warn_mohm, 0.01, 100}, {"resistance_bad_mohm", &Thresholds::resistance_bad_mohm, 0.01, 100},
    {"resistance_min_step_a", &Thresholds::resistance_min_step_a, 1, 500}, {"score_good", &Thresholds::score_good, 1, 100}, {"score_bad", &Thresholds::score_bad, 0, 99},
    {"grid_v_warn_low", &Thresholds::grid_v_warn_low, 50, 400}, {"grid_v_bad_low", &Thresholds::grid_v_bad_low, 30, 400}, {"grid_v_warn_high", &Thresholds::grid_v_warn_high, 50, 500},
    {"grid_v_bad_high", &Thresholds::grid_v_bad_high, 50, 500}, {"grid_hz_warn_low", &Thresholds::grid_hz_warn_low, 40, 65}, {"grid_hz_bad_low", &Thresholds::grid_hz_bad_low, 40, 65},
    {"grid_hz_warn_high", &Thresholds::grid_hz_warn_high, 40, 70}, {"grid_hz_bad_high", &Thresholds::grid_hz_bad_high, 40, 70}, {"out_v_warn_pct", &Thresholds::out_v_warn_pct, 0.5, 50},
    {"out_v_bad_pct", &Thresholds::out_v_bad_pct, 0.5, 80}, {"out_v_nominal", &Thresholds::out_v_nominal, 50, 500}, {"load_warn_percent", &Thresholds::load_warn_percent, 10, 200},
    {"load_bad_percent", &Thresholds::load_bad_percent, 10, 200}, {"bat_v_low_warn", &Thresholds::bat_v_low_warn, 5, 800}, {"bat_v_low_bad", &Thresholds::bat_v_low_bad, 5, 800},
    {"bat_v_high_warn", &Thresholds::bat_v_high_warn, 5, 900}, {"bat_v_high_bad", &Thresholds::bat_v_high_bad, 5, 900}, {"inv_temp_warn_c", &Thresholds::inv_temp_warn_c, 20, 200},
    {"inv_temp_bad_c", &Thresholds::inv_temp_bad_c, 20, 200}, {"nominal_v", &Thresholds::nominal_v, 0, 48},
};
constexpr std::size_t kThresholdParamCount = sizeof(kThresholdParams) / sizeof(kThresholdParams[0]);

inline bool known_profile(std::string_view profile) { return profile == "lfp" || profile == "nmc" || profile == "lto" || profile == "lead" || profile == "auto"; }
inline bool known_nominal(double v) { return v == 0 || v == 12 || v == 24 || v == 48; }

// The nominal voltage of one cell of a chemistry (lead-acid: one 2 V cell of the block).
inline double cell_nominal_v(std::string_view profile) {
  if (profile == "nmc") return 3.7;
  if (profile == "lto") return 2.4;
  if (profile == "lead") return 2.0;
  return 3.2;
}

// The nominal voltage of a 12, 24 or 48 V system from a voltage it reads.
inline double system_nominal_v(double volts) { return volts < 18 ? 12 : volts < 36 ? 24 : 48; }

// The limits of a chemistry: the defaults above are those of lithium iron phosphate. Lead-acid limits are per 2 V cell, held against the total voltage.
inline void apply_profile(Thresholds& t, std::string_view profile) {
  if (profile == "nmc") {
    t.profile = "nmc";
    t.cell_low_warn_v = 3.20; t.cell_low_bad_v = 2.80; t.cell_high_warn_v = 4.20; t.cell_high_bad_v = 4.30;
    t.spread_warn_v = 0.060; t.spread_bad_v = 0.200;
    t.cycles_warn = 800; t.cycles_bad = 1500;
  } else if (profile == "lto") {
    t.profile = "lto";
    t.cell_low_warn_v = 2.00; t.cell_low_bad_v = 1.70; t.cell_high_warn_v = 2.75; t.cell_high_bad_v = 2.85;
    t.cycles_warn = 15000; t.cycles_bad = 25000;
  } else if (profile == "lead") {
    t.profile = "lead";
    t.cell_low_warn_v = 1.95; t.cell_low_bad_v = 1.80; t.cell_high_warn_v = 2.42; t.cell_high_bad_v = 2.50;
    t.cycles_warn = 500; t.cycles_bad = 1200;
  } else {
    t.profile = profile == "auto" ? "auto" : "lfp";
  }
}

// The pairs of limits that must keep their order: {the warning, the bad one, the warning is the larger}. A pair out of order goes back to its defaults.
struct PairRule { double Thresholds::*warn; double Thresholds::*bad; bool warn_is_larger; const char* name; };
constexpr PairRule kPairs[] = {
    {&Thresholds::cell_low_warn_v, &Thresholds::cell_low_bad_v, true, "cell_low"}, {&Thresholds::cell_high_warn_v, &Thresholds::cell_high_bad_v, false, "cell_high"},
    {&Thresholds::spread_warn_v, &Thresholds::spread_bad_v, false, "spread"}, {&Thresholds::soh_warn_percent, &Thresholds::soh_bad_percent, true, "soh"},
    {&Thresholds::capacity_warn_ratio, &Thresholds::capacity_bad_ratio, true, "capacity"}, {&Thresholds::cycles_warn, &Thresholds::cycles_bad, false, "cycles"},
    {&Thresholds::history_warn, &Thresholds::history_bad, false, "history"}, {&Thresholds::temp_high_warn_c, &Thresholds::temp_high_bad_c, false, "temp_high"},
    {&Thresholds::temp_low_warn_c, &Thresholds::temp_low_bad_c, true, "temp_low"}, {&Thresholds::temp_spread_warn_c, &Thresholds::temp_spread_bad_c, false, "temp_spread"},
    {&Thresholds::mos_temp_warn_c, &Thresholds::mos_temp_bad_c, false, "mos_temp"}, {&Thresholds::resistance_warn_mohm, &Thresholds::resistance_bad_mohm, false, "resistance"},
    {&Thresholds::score_good, &Thresholds::score_bad, true, "score"}, {&Thresholds::grid_v_warn_low, &Thresholds::grid_v_bad_low, true, "grid_v_low"},
    {&Thresholds::grid_v_warn_high, &Thresholds::grid_v_bad_high, false, "grid_v_high"}, {&Thresholds::grid_hz_warn_low, &Thresholds::grid_hz_bad_low, true, "grid_hz_low"},
    {&Thresholds::grid_hz_warn_high, &Thresholds::grid_hz_bad_high, false, "grid_hz_high"}, {&Thresholds::out_v_warn_pct, &Thresholds::out_v_bad_pct, false, "out_v"},
    {&Thresholds::load_warn_percent, &Thresholds::load_bad_percent, false, "load"}, {&Thresholds::bat_v_low_warn, &Thresholds::bat_v_low_bad, true, "bat_v_low"},
    {&Thresholds::bat_v_high_warn, &Thresholds::bat_v_high_bad, false, "bat_v_high"}, {&Thresholds::inv_temp_warn_c, &Thresholds::inv_temp_bad_c, false, "inv_temp"},
};

// Reads a settings file. `out` starts from the defaults of the profile the file names, and only the keys that are there and in range change it. `problems` lists what was refused
// (a key that is unknown, a value out of range or not a number, two limits out of order); a file that is not JSON gives the defaults and says so. True when nothing was refused.
inline bool load_thresholds(std::string_view text, Thresholds& out, std::vector<std::string>* problems = nullptr) {
  const auto problem = [&](const std::string& what) { if (problems && problems->size() < 24) problems->push_back(what); };
  out = Thresholds();
  json::Value doc;
  if (!json::parse(text, doc) || !doc.is_object()) { problem("not_json"); return false; }
  bool clean = true;
  const std::string profile = doc.string_or("profile", "lfp");
  if (!known_profile(profile)) { problem("profile"); clean = false; }
  else apply_profile(out, profile);
  const Thresholds profile_defaults = out;
  for (std::size_t i = 0; i < doc.names.size(); ++i) {
    const std::string& name = doc.names[i];
    if (name == "profile" || name == "schema") continue;
    const ThresholdParam* found = nullptr;
    for (const ThresholdParam& p : kThresholdParams) if (name == p.name) found = &p;
    if (found == nullptr) { problem("unknown:" + name); clean = false; continue; }
    const json::Value& v = doc.items[i];
    if (!v.is_number() || !std::isfinite(v.number) || v.number < found->lowest || v.number > found->highest) { problem("range:" + name); clean = false; continue; }
    if (found->member == &Thresholds::nominal_v && !known_nominal(v.number)) { problem("range:" + name); clean = false; continue; }   // 0, 12, 24 or 48
    out.*(found->member) = v.number;
  }
  for (const PairRule& r : kPairs) {
    const double w = out.*(r.warn), b = out.*(r.bad);
    if (r.warn_is_larger ? w < b : w > b) {
      problem(std::string("order:") + r.name);
      clean = false;
      out.*(r.warn) = profile_defaults.*(r.warn);
      out.*(r.bad) = profile_defaults.*(r.bad);
    }
  }
  return clean;
}

// The file with every key at its default (what is written the first time, so that a person can edit it).
inline std::string default_thresholds_json(std::string_view profile = "lfp") {
  Thresholds t;
  apply_profile(t, profile);
  json::Writer w;
  w.begin_object().field("schema", 1).field("profile", t.profile);
  for (const ThresholdParam& p : kThresholdParams) w.key(p.name).number(t.*(p.member));
  w.end_object();
  return w.str();
}

// ---- the evaluation ---------------------------------------------------------------------------------------------------------------------------

enum class Level : std::uint8_t { kInfo, kWarning, kBad };

struct Reason {
  std::string key;       // "cell_low", "cell_spread", "capacity_low", "fault" ... (the screen has a text for each one: "rs_<key>")
  Level level = Level::kWarning;
  double value = kUnknown, limit = kUnknown;
  std::string detail;    // for a fault: its key and the word the unit used; for a cell: which one
  int points = 0;
};

struct Evaluation {
  Verdict verdict = Verdict::kDoubtful;
  int score = 0;
  bool enough_data = false;
  std::vector<Reason> reasons;
};

namespace detail {
inline void reason(Evaluation& e, const char* key, Level level, double value, double limit, const std::string& detail = "") {
  int points = level == Level::kBad ? 30 : level == Level::kWarning ? 12 : 0;
  e.reasons.push_back({key, level, value, limit, detail, points});
}
// two-sided helper: `value` against a warn and a bad limit; `high` says which side is the dangerous one
inline void judge(Evaluation& e, const char* key, double value, double warn, double bad, bool high, const std::string& detail = "") {
  if (!known(value)) return;
  if (high ? value >= bad : value <= bad) reason(e, key, Level::kBad, value, bad, detail);
  else if (high ? value >= warn : value <= warn) reason(e, key, Level::kWarning, value, warn, detail);
}
inline void finish(Evaluation& e, const Thresholds& t) {
  int total = 0;
  bool bad = false, warn = false;
  for (const Reason& r : e.reasons) {
    total += r.points;
    bad = bad || r.level == Level::kBad;
    warn = warn || r.level == Level::kWarning;
  }
  e.score = std::max(0, 100 - total);
  if (!e.enough_data) { e.verdict = Verdict::kDoubtful; return; }
  e.verdict = (bad || e.score < t.score_bad) ? Verdict::kBad : (warn || e.score < t.score_good) ? Verdict::kDoubtful : Verdict::kGood;
}
inline void faults_to_reasons(Evaluation& e, const std::vector<Fault>& faults) {
  for (const Fault& f : faults) {
    if (f.severity == Severity::kInfo) continue;
    const Level level = f.severity == Severity::kFault ? Level::kBad : Level::kWarning;
    int points = f.severity == Severity::kFault ? 35 : f.severity == Severity::kAlarm ? 15 : 8;
    e.reasons.push_back({"fault", level, kUnknown, kUnknown, f.key + (f.raw.empty() ? "" : " | " + f.raw), points});
  }
}
}  // namespace detail

// The resistance of the pack from two readings at different currents, in milliohms; unknown when the current step is too small to say.
inline double estimate_resistance_mohm(double v1, double i1, double v2, double i2, double min_step_a) {
  if (!known(v1) || !known(i1) || !known(v2) || !known(i2) || std::fabs(i1 - i2) < min_step_a) return kUnknown;
  return std::fabs((v1 - v2) / (i1 - i2)) * 1000.0;
}

// The thresholds that apply to a reading: the profile "auto" decides by the highest cell (above 3.8 V it is not iron phosphate).
inline Thresholds thresholds_for(const BatteryReading& r, const Thresholds& base) {
  Thresholds t = base;
  if (base.profile == "auto") {
    const double high = r.cell_max();
    apply_profile(t, known(high) && high > 3.8 ? "nmc" : "lfp");
    // only the limits the profile sets are taken from it; the others stay as the file said
    t.profile = "auto";
    Thresholds from_file = base;
    const Thresholds chem = t;
    t = from_file;
    t.cell_low_warn_v = chem.cell_low_warn_v; t.cell_low_bad_v = chem.cell_low_bad_v; t.cell_high_warn_v = chem.cell_high_warn_v; t.cell_high_bad_v = chem.cell_high_bad_v;
    t.spread_warn_v = chem.spread_warn_v; t.spread_bad_v = chem.spread_bad_v; t.cycles_warn = chem.cycles_warn; t.cycles_bad = chem.cycles_bad;
  }
  return t;
}

// The cells in series of a pack: the ones it says it has, or the nominal voltage over the cell's; a lead-acid battery with no nominal voltage set takes it from its reading.
// 0 when it cannot be told.
inline int pack_series(const BatteryReading& r, const Thresholds& t) {
  if (r.cells_expected > 0) return r.cells_expected;
  double nominal = t.nominal_v;
  if (nominal <= 0 && t.profile == "lead" && known(r.pack_v) && r.pack_v > 1) nominal = system_nominal_v(r.pack_v);
  if (nominal <= 0) return 0;
  return static_cast<int>(std::lround(nominal / cell_nominal_v(t.profile)));
}

inline Evaluation evaluate(const BatteryReading& r, const Thresholds& base) {
  const Thresholds t = thresholds_for(r, base);
  Evaluation e;
  e.enough_data = r.valid && (!r.cells_v.empty() || known(r.pack_v));
  if (!r.valid) { detail::reason(e, "no_data", Level::kInfo, kUnknown, kUnknown); detail::finish(e, t); return e; }
  if (!e.enough_data) detail::reason(e, "no_data", Level::kInfo, kUnknown, kUnknown);
  // cells
  const double low = r.cell_min(), high = r.cell_max();
  detail::judge(e, "cell_low", low, t.cell_low_warn_v, t.cell_low_bad_v, false);
  detail::judge(e, "cell_high", high, t.cell_high_warn_v, t.cell_high_bad_v, true);
  if (known(low) && known(high)) {
    const double relax = known(r.current_a) && std::fabs(r.current_a) > t.spread_relax_current_a ? t.spread_relax_factor : 1.0;
    detail::judge(e, "cell_spread", high - low, t.spread_warn_v * relax, t.spread_bad_v * relax, true);
  }
  if (r.cells_expected > 0 && !r.cells_v.empty() && static_cast<int>(r.cells_v.size()) != r.cells_expected)
    detail::reason(e, "cells_missing", Level::kWarning, static_cast<double>(r.cells_v.size()), static_cast<double>(r.cells_expected));
  for (double v : r.cells_v) if (v >= 0 && v < 0.1) { detail::reason(e, "cell_unread", Level::kWarning, v, 0.1); break; }
  // the pack, when its cells are not read: its voltage against the cell limits times the cells in series
  const int series = pack_series(r, t);
  if (r.cells_v.empty() && known(r.pack_v) && series > 0) {
    detail::judge(e, "pack_low", r.pack_v, t.cell_low_warn_v * series, t.cell_low_bad_v * series, false);
    detail::judge(e, "pack_high", r.pack_v, t.cell_high_warn_v * series, t.cell_high_bad_v * series, true);
  }
  // health and life
  if (r.soh_percent >= 0) detail::judge(e, "soh_low", r.soh_percent, t.soh_warn_percent, t.soh_bad_percent, false);
  const double nominal = r.rated_ah > 0 ? r.rated_ah : -1;
  if (r.full_ah > 0 && nominal > 0) detail::judge(e, "capacity_low", r.full_ah / nominal, t.capacity_warn_ratio, t.capacity_bad_ratio, false);
  if (r.cycles >= 0) detail::judge(e, "cycles_high", r.cycles, t.cycles_warn, t.cycles_bad, true);
  if (r.history_events >= 0) detail::judge(e, "history_events", r.history_events, t.history_warn, t.history_bad, true);
  // temperatures
  detail::judge(e, "temp_high", r.temp_max(), t.temp_high_warn_c, t.temp_high_bad_c, true);
  // a cold battery is only a danger while it is being charged
  if (!known(r.current_a) || r.current_a > 0.5) detail::judge(e, "temp_low", r.temp_min(), t.temp_low_warn_c, t.temp_low_bad_c, false);
  if (r.temps_c.size() >= 2) detail::judge(e, "temp_spread", r.temp_max() - r.temp_min(), t.temp_spread_warn_c, t.temp_spread_bad_c, true);
  detail::judge(e, "mos_temp_high", r.mos_temp_c, t.mos_temp_warn_c, t.mos_temp_bad_c, true);
  // resistance, per cell and for a cell of 100 Ah
  const std::size_t cells = !r.cells_v.empty() ? r.cells_v.size() : (r.cells_expected > 0 ? static_cast<std::size_t>(r.cells_expected) : 0);
  if (known(r.resistance_mohm) && cells > 0) {
    const double scale = r.rated_ah > 0 ? r.rated_ah / 100.0 : 1.0;
    detail::judge(e, "resistance_high", r.resistance_mohm / static_cast<double>(cells) * scale, t.resistance_warn_mohm, t.resistance_bad_mohm, true);
  }
  // the switches of the battery open with no fault told
  if ((r.charge_mos == 0 || r.discharge_mos == 0) && r.faults.empty() && r.faults_read) detail::reason(e, "switch_open", Level::kWarning, kUnknown, kUnknown, r.charge_mos == 0 ? "charge" : "discharge");
  detail::faults_to_reasons(e, r.faults);
  if (!r.faults_read) detail::reason(e, "faults_unknown", Level::kInfo, kUnknown, kUnknown);
  detail::finish(e, t);
  return e;
}

inline Evaluation evaluate(const InverterReading& r, const Thresholds& t) {
  Evaluation e;
  e.enough_data = r.valid && (known(r.out_v) || known(r.battery_v) || known(r.grid_v) || known(r.pv_v));
  if (!r.valid || !e.enough_data) detail::reason(e, "no_data", Level::kInfo, kUnknown, kUnknown);
  if (r.valid) {
    // the grid is only judged while the inverter is connected to it
    const bool on_grid = r.mode == "line" || r.mode == "bypass" || r.mode.empty();
    if (on_grid && known(r.grid_v) && r.grid_v > 10) {
      detail::judge(e, "grid_voltage", r.grid_v, t.grid_v_warn_low, t.grid_v_bad_low, false);
      detail::judge(e, "grid_voltage", r.grid_v, t.grid_v_warn_high, t.grid_v_bad_high, true);
    }
    if (on_grid && known(r.grid_hz) && r.grid_hz > 10) {
      detail::judge(e, "grid_frequency", r.grid_hz, t.grid_hz_warn_low, t.grid_hz_bad_low, false);
      detail::judge(e, "grid_frequency", r.grid_hz, t.grid_hz_warn_high, t.grid_hz_bad_high, true);
    }
    if (known(r.out_v) && r.out_v > 10) detail::judge(e, "output_voltage", std::fabs(r.out_v - t.out_v_nominal) / t.out_v_nominal * 100.0, t.out_v_warn_pct, t.out_v_bad_pct, true);
    detail::judge(e, "load_high", r.load_percent, t.load_warn_percent, t.load_bad_percent, true);
    if (known(r.battery_v) && r.battery_v > 1) {
      // the limits are written for 48 V: a 12 or 24 V inverter (set, or told by the voltage it reads) holds them scaled
      const double scale = (t.nominal_v > 0 ? t.nominal_v : system_nominal_v(r.battery_v)) / 48.0;
      detail::judge(e, "battery_voltage_low", r.battery_v, t.bat_v_low_warn * scale, t.bat_v_low_bad * scale, false);
      detail::judge(e, "battery_voltage_high", r.battery_v, t.bat_v_high_warn * scale, t.bat_v_high_bad * scale, true);
    }
    detail::judge(e, "temp_high", r.temp_c, t.inv_temp_warn_c, t.inv_temp_bad_c, true);
    if (r.mode == "fault") detail::reason(e, "mode_fault", Level::kBad, kUnknown, kUnknown);
    detail::faults_to_reasons(e, r.faults);
    if (!r.faults_read) detail::reason(e, "faults_unknown", Level::kInfo, kUnknown, kUnknown);
  }
  detail::finish(e, t);
  return e;
}

}  // namespace armor::solarhmi::tester
