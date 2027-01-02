// ARMOR-NODE-SOLAR-HMI - the screen of the battery and inverter checker (LVGL 9, 1024 x 600). READ ONLY: it asks a unit what it says of itself and judges the answer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "tester_ui.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <utility>
#include <vector>

#include "lvgl.h"
#include "screen_model.hpp"
#include "screen_text.hpp"
#include "tester_choice.hpp"
#include "tester_report.hpp"

LV_FONT_DECLARE(solar_font_latin_s)
LV_FONT_DECLARE(solar_font_latin_m)
LV_FONT_DECLARE(solar_font_ja_s)
LV_FONT_DECLARE(solar_font_ja_m)
LV_FONT_DECLARE(solar_font_zh_s)
LV_FONT_DECLARE(solar_font_zh_m)

namespace armor::solarhmi::tester_ui {
namespace {

namespace tester = ::armor::solarhmi::tester;

enum class Stage { kWarning, kSetup, kRunning, kResult, kFailed, kReport };

// what a touch asks for
enum Code : int { kArm = 1, kStart, kStop, kBackToSetup, kShowReport, kSaveReport, kLeave, kAddressDown, kAddressUp, kModuleBase = 200 };
enum Row : int { kMake = 0, kModel, kProtocol, kPort, kSpeed, kRows };
namespace choice = ::armor::solarhmi::tester::choice;

Context g_context;
std::size_t g_language = 0;
lv_obj_t* g_screen = nullptr;
lv_obj_t* g_previous = nullptr;
lv_timer_t* g_timer = nullptr;
lv_obj_t* g_status = nullptr;
Stage g_stage = Stage::kWarning;
tester::Session g_session;
bool g_inverters = false;
std::size_t g_protocol = 0;    // an index of tester::kProtocols
choice::Choice g_choice;       // what the five lists say
lv_obj_t* g_list[kRows] = {};
int g_address = 0;               // the Modbus unit or the Pylontech/Dyness battery asked; 0: the usual one of the reader (2 for a Pylontech or Dyness master)
// The address asked: the chosen one, or the usual one of the reader.
int shown_address() { return g_address > 0 ? g_address : tester::usual_address(tester::kProtocols[g_protocol].key); }
std::vector<tester::Evaluation> g_evaluations;
std::size_t g_module = 0;
tester::Thresholds g_thresholds;
std::string g_when, g_report_text, g_saved;
bool g_saved_ok = true;

void build();

std::string_view language() { return text::kLanguages[g_language]; }
std::string word(const char* key) { return std::string(text::word(key, language())); }
std::string word(const std::string& key) { return std::string(text::word(key, language())); }
const tester::Words& words() {
  static const tester::Words w = [](const char* key) { return std::string(text::word(key, language())); };
  return w;
}

const lv_font_t* small_font() { return language() == "ja" ? &solar_font_ja_s : language() == "zh" ? &solar_font_zh_s : &solar_font_latin_s; }
const lv_font_t* normal_font() { return language() == "ja" ? &solar_font_ja_m : language() == "zh" ? &solar_font_zh_m : &solar_font_latin_m; }

lv_obj_t* box(int x, int y, int w, int h, std::uint32_t colour, int radius = 8) {
  lv_obj_t* object = lv_obj_create(g_screen);
  lv_obj_remove_style_all(object);
  lv_obj_set_pos(object, x, y);
  lv_obj_set_size(object, w, h);
  lv_obj_set_style_bg_color(object, lv_color_hex(colour), 0);
  lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(object, radius, 0);
  lv_obj_remove_flag(object, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(object, LV_OBJ_FLAG_CLICKABLE);
  return object;
}

lv_obj_t* label(lv_obj_t* parent, int x, int y, int width, const std::string& value, const lv_font_t* font, std::uint32_t colour) {
  lv_obj_t* object = lv_label_create(parent);
  lv_obj_set_pos(object, x, y);
  lv_obj_set_width(object, width);
  lv_obj_set_style_text_font(object, font, 0);
  lv_obj_set_style_text_color(object, lv_color_hex(colour), 0);
  lv_label_set_long_mode(object, LV_LABEL_LONG_MODE_DOTS);
  lv_obj_set_height(object, lv_font_get_line_height(font));
  lv_label_set_text(object, value.c_str());
  return object;
}

// A text that wraps over several lines.
lv_obj_t* paragraph(lv_obj_t* parent, int x, int y, int width, const std::string& value, const lv_font_t* font, std::uint32_t colour) {
  lv_obj_t* object = label(parent, x, y, width, "", font, colour);
  lv_label_set_long_mode(object, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_height(object, LV_SIZE_CONTENT);
  lv_label_set_text(object, value.c_str());
  return object;
}

void on_press(lv_event_t* event);

lv_obj_t* button(int x, int y, int w, int h, const std::string& value, int code, std::uint32_t colour = 0x38BDF8, std::uint32_t ink = 0x0B1220) {
  lv_obj_t* object = box(x, y, w, h, colour);
  lv_obj_add_flag(object, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(object, on_press, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<std::intptr_t>(code)));
  lv_obj_t* caption = label(object, 6, (h - lv_font_get_line_height(normal_font())) / 2, w - 12, value, normal_font(), ink);
  lv_obj_set_style_text_align(caption, LV_TEXT_ALIGN_CENTER, 0);
  return object;
}

std::uint32_t verdict_colour(tester::Verdict v) { return v == tester::Verdict::kGood ? 0x22C55E : v == tester::Verdict::kDoubtful ? 0xF59E0B : 0xEF4444; }
std::uint32_t level_colour(tester::Level l) { return l == tester::Level::kBad ? 0xEF4444 : l == tester::Level::kWarning ? 0xF59E0B : 0x9FB0C7; }
std::uint32_t severity_colour(tester::Severity s) { return s == tester::Severity::kFault ? 0xEF4444 : s == tester::Severity::kAlarm ? 0xF97316 : s == tester::Severity::kWarning ? 0xF59E0B : 0x9FB0C7; }

std::uint64_t now() { return g_context.now_ms ? g_context.now_ms() : 0; }

void later() {
  lv_async_call([](void*) { build(); }, nullptr);
}

std::string number(double v, int decimals) {
  if (!tester::known(v)) return "-";
  char text[40];
  std::snprintf(text, sizeof text, "%.*f", decimals, v);
  return text;
}

tester::Verdict overall() {
  tester::Verdict v = tester::Verdict::kGood;
  for (const tester::Evaluation& e : g_evaluations) if (static_cast<int>(e.verdict) > static_cast<int>(v)) v = e.verdict;
  return v;
}

// ---- reading ---------------------------------------------------------------------------------------------------------------------------------------

bool begin_check() {
  const tester::ProtocolInfo& info = tester::kProtocols[g_protocol];
  tester::SessionConfig config;
  config.protocol = info.key;
  config.address = static_cast<std::uint8_t>(tester::has_address(info.key) ? shown_address() : 0);
  if (std::string_view(g_choice.protocol) == info.key) {
    config.port = static_cast<int>(g_choice.port);
    config.baud = g_choice.baud;
  }
  if (g_context.demo) {   // the made-up units of the demonstration speak these two protocols
    config.protocol = g_inverters ? "voltronic-pi30" : "daly";
    config.address = 1;
    config.port = -1;
    config.baud = 0;
  }
  g_session.arm(true);
  g_evaluations.clear();
  g_module = 0;
  g_saved.clear();
  if (g_context.line == nullptr || !g_session.start(*g_context.line, config, now())) {
    g_stage = Stage::kFailed;
    return false;
  }
  g_stage = Stage::kRunning;
  return true;
}

void finish_check() {
  g_thresholds = g_context.thresholds ? g_context.thresholds() : tester::Thresholds();
  g_when = g_context.clock ? g_context.clock() : "";
  g_evaluations.clear();
  if (g_session.state() != tester::State::kDone) {
    g_stage = Stage::kFailed;
    return;
  }
  if (g_session.has_inverter()) g_evaluations.push_back(tester::evaluate(g_session.inverter(), g_thresholds));
  else for (const tester::BatteryReading& r : g_session.batteries()) g_evaluations.push_back(tester::evaluate(r, g_thresholds));
  g_stage = Stage::kResult;
}

std::string report_for_module() {
  if (g_evaluations.empty()) return "";
  if (g_session.has_inverter()) return tester::report_text(g_session.inverter(), g_evaluations[0], g_when, words());
  return tester::report_text(g_session.batteries()[std::min(g_module, g_session.batteries().size() - 1)], g_evaluations[std::min(g_module, g_evaluations.size() - 1)], g_when, words());
}

void save_report() {
  if (!g_context.save || g_evaluations.empty()) return;
  std::string kind, json;
  if (g_session.has_inverter()) {
    kind = "inverter";
    json = tester::report_json(g_session.inverter(), g_evaluations[0], g_thresholds, g_when);
  } else {
    kind = "battery";
    const std::size_t at = std::min(g_module, g_session.batteries().size() - 1);
    json = tester::report_json(g_session.batteries()[at], g_evaluations[std::min(g_module, g_evaluations.size() - 1)], g_thresholds, g_when);
  }
  g_saved_ok = g_context.save(kind, report_for_module(), json);
  g_saved = word(g_saved_ok ? "tester_saved" : "tester_err_failed");
}

void tick(lv_timer_t*) {
  if (g_stage != Stage::kRunning) return;
  const tester::State state = g_session.step(now());
  if (state != tester::State::kRunning) {
    finish_check();
    later();
    return;
  }
  if (g_status != nullptr) {
    std::string line = word("tester_asked") + ": " + std::to_string(g_session.requests_sent()) + "   " + word("tester_attempt") + ": " + std::to_string(g_session.attempt() + 1) + "   " + g_session.asking();
    lv_label_set_text(g_status, line.c_str());
  }
}

tester::Kind kind() { return g_inverters ? tester::Kind::kInverter : tester::Kind::kBattery; }

const char* kind_name() { return g_inverters ? "inverter" : "battery"; }

// g_protocol follows the choice: the rest of the screen reads the protocol from it.
void follow_choice() {
  const std::size_t before = g_protocol;
  for (std::size_t i = 0; i < tester::kProtocolCount; ++i)
    if (std::string_view(g_choice.protocol) == tester::kProtocols[i].key) g_protocol = i;
  if (g_protocol != before) g_address = 0;   // another reader starts from its own usual address
}

void remember() {
  if (g_context.save_choice) g_context.save_choice(kind_name(), choice::serialize(g_choice));
}

// A line of a list was chosen: what comes after it goes back to its usual value.
void chosen(int row, std::size_t at) {
  const std::size_t equipment = g_choice.equipment;
  if (row == kMake) {
    const std::vector<std::string_view> list = choice::brands(kind());
    if (at < list.size()) g_choice = choice::usual(choice::models(kind(), list[at])[0]);
  } else if (row == kModel) {
    const std::vector<std::size_t> list = choice::models(kind(), tester::kEquipment[equipment].brand);
    if (at < list.size()) g_choice = choice::usual(list[at]);
  } else if (row == kProtocol) {
    const std::vector<const char*> list = choice::protocols(equipment);
    if (at < list.size()) choice::set_protocol(g_choice, list[at]);
  } else if (row == kPort) {
    const std::vector<tester::Port> list = choice::ports(g_choice.protocol);
    if (at < list.size()) g_choice.port = list[at];
  } else if (row == kSpeed) {
    const std::vector<int> list = choice::speeds(g_choice.protocol);
    if (at < list.size()) g_choice.baud = list[at];
  }
  follow_choice();
  remember();
}

void on_list(lv_event_t* event) {
  const int row = static_cast<int>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  lv_obj_t* list = static_cast<lv_obj_t*>(lv_event_get_target(event));
  chosen(row, lv_dropdown_get_selected(list));
  later();
}

// ---- touches -------------------------------------------------------------------------------------------------------------------------------------

void on_press(lv_event_t* event) {
  const int code = static_cast<int>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  if (code >= kModuleBase) {
    g_module = static_cast<std::size_t>(code - kModuleBase);
    later();
    return;
  }
  switch (code) {
    case kArm: arm_now(); return;
    case kAddressDown: g_address = std::max(1, shown_address() - 1); later(); return;
    case kAddressUp: g_address = std::min(247, shown_address() + 1); later(); return;
    case kStart: remember(); begin_check(); later(); return;
    case kStop: g_session.stop(); g_stage = Stage::kSetup; later(); return;
    case kBackToSetup: g_stage = Stage::kSetup; later(); return;
    case kShowReport: g_report_text = report_for_module(); g_stage = Stage::kReport; later(); return;
    case kSaveReport: save_report(); later(); return;
    case kLeave:
      lv_async_call([](void*) { close(); }, nullptr);
      return;
    default: return;
  }
}

// ---- the stages ------------------------------------------------------------------------------------------------------------------------------------

void title(const std::string& value) {
  label(g_screen, 24, 12, 640, value, normal_font(), 0x38BDF8);
  lv_obj_t* ports = label(g_screen, 680, 16, 320, "RS485 / RS232 / UART / CAN", small_font(), 0x9FB0C7);
  lv_obj_set_style_text_align(ports, LV_TEXT_ALIGN_RIGHT, 0);
}

void page_warning() {
  title(word(g_inverters ? "tester_entry_inverter" : "tester_entry_battery"));
  box(24, 64, 976, 360, 0x162033, 10);
  label(g_screen, 44, 84, 936, word("tester_warning_title"), normal_font(), 0xF59E0B);
  paragraph(g_screen, 44, 130, 936, word("tester_warning"), normal_font(), 0xF1F5F9);
  paragraph(g_screen, 44, 336, 936, word("tester_help"), small_font(), 0x9FB0C7);
  button(24, 460, 460, 80, word("back"), kLeave, 0x334155, 0xF1F5F9);
  button(540, 460, 460, 80, word("tester_arm"), kArm, 0xF59E0B);
}

// One of the five lists: its name on the left, the list on the right. The open list is as tall as the screen lets it be and scrolls.
void list_row(int row, const char* name, const std::string& options, std::size_t selected, std::size_t count, std::uint32_t ink) {
  const int y = 60 + row * 62;
  label(g_screen, 24, y + 15, 190, word(name), small_font(), 0x9FB0C7);
  lv_obj_t* list = lv_dropdown_create(g_screen);
  g_list[row] = list;
  lv_obj_set_pos(list, 220, y);
  lv_obj_set_size(list, 780, 54);
  lv_dropdown_set_options(list, options.c_str());
  lv_dropdown_set_selected(list, static_cast<std::uint32_t>(selected));
  lv_obj_set_style_text_font(list, small_font(), 0);
  lv_obj_set_style_text_font(list, &lv_font_montserrat_14, LV_PART_INDICATOR);
  lv_obj_set_style_text_color(list, lv_color_hex(ink), 0);
  lv_obj_set_style_bg_color(list, lv_color_hex(0x162033), 0);
  lv_obj_set_style_border_color(list, lv_color_hex(0x334155), 0);
  lv_obj_set_style_pad_ver(list, 17, 0);
  lv_obj_t* open = lv_dropdown_get_list(list);
  lv_obj_set_style_text_font(open, small_font(), 0);
  lv_obj_set_style_text_line_space(open, 24, 0);   // lines a finger can hit
  lv_obj_set_style_text_color(open, lv_color_hex(0xF1F5F9), 0);
  lv_obj_set_style_bg_color(open, lv_color_hex(0x162033), 0);
  lv_obj_set_style_max_height(open, 340, 0);
  if (count < 2) {   // only one value is admitted: it looks like the others, without the arrow, and does not open
    lv_obj_add_state(list, LV_STATE_DISABLED);
    lv_dropdown_set_symbol(list, nullptr);
    lv_obj_set_style_color_filter_opa(list, LV_OPA_TRANSP, static_cast<lv_style_selector_t>(LV_PART_MAIN) | static_cast<lv_style_selector_t>(LV_STATE_DISABLED));
  }
  lv_obj_add_event_cb(list, on_list, LV_EVENT_VALUE_CHANGED, reinterpret_cast<void*>(static_cast<std::intptr_t>(row)));
}

void add_option(std::string& options, const std::string& value) {
  if (!options.empty()) options += '\n';
  options += value;
}

void page_setup() {
  title(word(g_inverters ? "tester_entry_inverter" : "tester_entry_battery"));
  const tester::Equipment& model = tester::kEquipment[g_choice.equipment];
  const bool community = model.source == tester::Source::kCommunity;
  std::string options;
  std::size_t selected = 0;

  const std::vector<std::string_view> makes = choice::brands(kind());
  for (std::size_t i = 0; i < makes.size(); ++i) {
    if (makes[i] == model.brand) selected = i;
    add_option(options, std::string(makes[i]) + (choice::unverified(kind(), makes[i]) ? "  (?)" : ""));
  }
  list_row(kMake, "tester_make", options, selected, makes.size(), 0xF1F5F9);

  options.clear();
  selected = 0;
  const std::vector<std::size_t> its_models = choice::models(kind(), model.brand);
  for (std::size_t i = 0; i < its_models.size(); ++i) {
    const tester::Equipment& e = tester::kEquipment[its_models[i]];
    if (its_models[i] == g_choice.equipment) selected = i;
    add_option(options, std::string(e.model) + (e.source == tester::Source::kCommunity ? "  (?)" : ""));
  }
  list_row(kModel, "tester_model", options, selected, its_models.size(), community ? 0xF59E0B : 0xF1F5F9);

  options.clear();
  selected = 0;
  const std::vector<const char*> readers = choice::protocols(g_choice.equipment);
  for (std::size_t i = 0; i < readers.size(); ++i) {
    if (std::string_view(readers[i]) == g_choice.protocol) selected = i;
    add_option(options, tester::protocol(readers[i])->name);
  }
  list_row(kProtocol, "tester_protocol", options, selected, readers.size(), 0xF1F5F9);

  options.clear();
  selected = 0;
  const std::vector<tester::Port> its_ports = choice::ports(g_choice.protocol);
  for (std::size_t i = 0; i < its_ports.size(); ++i) {
    if (its_ports[i] == g_choice.port) selected = i;
    const tester::Port p = its_ports[i];
    add_option(options, p == tester::Port::kRs485 ? "RS485" : p == tester::Port::kRs232 ? "RS232" : p == tester::Port::kTtl ? "TTL UART" : "CAN");
  }
  const bool missing = choice::needs_adapter(g_choice.port) && !g_context.adapter && !g_context.simulated;
  list_row(kPort, "tester_port", options, selected, its_ports.size(), missing ? 0xF59E0B : 0xF1F5F9);

  options.clear();
  selected = 0;
  const std::vector<int> its_speeds = choice::speeds(g_choice.protocol);
  for (std::size_t i = 0; i < its_speeds.size(); ++i) {
    if (its_speeds[i] == g_choice.baud) selected = i;
    add_option(options, std::to_string(its_speeds[i]) + (g_choice.port == tester::Port::kCan ? " kbit/s" : ""));
  }
  list_row(kSpeed, "tester_speed", options, selected, its_speeds.size(), 0xF1F5F9);

  // what the chosen reader was written from (a community description says so), then what the port needs
  label(g_screen, 24, 380, 976, word(community ? "tester_community" : "tester_documented"), small_font(), community ? 0xF59E0B : 0x9FB0C7);
  if (missing) label(g_screen, 24, 412, 976, word("tester_needs_adapter"), small_font(), 0xF59E0B);
  else label(g_screen, 24, 412, 976, std::string(choice::wiring(g_choice.port)) + (g_choice.port == tester::Port::kCan && g_context.can_ack ? " (ACK)" : ""), small_font(), 0x9FB0C7);
  if (g_context.simulated && choice::needs_adapter(g_choice.port)) label(g_screen, 24, 444, 976, word("tester_simulated"), small_font(), 0xF59E0B);
  // the address of a Modbus unit, or of the Pylontech or Dyness battery asked (its DIP switches; 2 is the master)
  const tester::ProtocolInfo& chosen = tester::kProtocols[g_protocol];
  if (tester::has_address(chosen.key)) {
    label(g_screen, 740, 486, 120, word("tester_address"), small_font(), 0x9FB0C7);
    button(860, 478, 48, 44, "-", kAddressDown, 0x334155, 0xF1F5F9);
    label(g_screen, 912, 488, 40, std::to_string(shown_address()), small_font(), 0xF1F5F9);
    button(952, 478, 48, 44, "+", kAddressUp, 0x334155, 0xF1F5F9);
  }
  button(24, 530, 260, 56, word("back"), kLeave, 0x334155, 0xF1F5F9);
  button(740, 530, 260, 56, word("tester_start"), kStart);
}

void page_running() {
  const tester::ProtocolInfo& info = tester::kProtocols[g_protocol];
  title(std::string(g_inverters ? word("tester_title_inverter") : word("tester_title_battery")));
  box(24, 64, 976, 150, 0x162033, 10);
  label(g_screen, 44, 84, 936, info.name, normal_font(), 0xF1F5F9);
  label(g_screen, 44, 128, 936, word("tester_status_reading"), normal_font(), 0x38BDF8);
  g_status = label(g_screen, 44, 172, 936, "", small_font(), 0x9FB0C7);
  button(24, 530, 300, 56, word("tester_stop"), kStop, 0xEF4444, 0xF1F5F9);
}

int reading_lines(int x, int y) {   // returns where the next line would go
  const tester::BatteryReading* r = g_session.has_inverter() || g_session.batteries().empty() ? nullptr : &g_session.batteries()[std::min(g_module, g_session.batteries().size() - 1)];
  const tester::InverterReading* inv = g_session.has_inverter() ? &g_session.inverter() : nullptr;
  std::vector<std::pair<std::string, std::string>> rows;
  if (r != nullptr) {
    rows = {{word("voltage"), number(r->pack_v, 2) + " V"}, {word("current"), number(r->current_a, 1) + " A"}, {word("soc"), r->soc_percent >= 0 ? std::to_string(r->soc_percent) + " %" : "-"},
            {word("min"), number(r->cell_min(), 3) + " V"}, {word("max"), number(r->cell_max(), 3) + " V"}, {word("temperature"), number(r->temp_min(), 1) + " .. " + number(r->temp_max(), 1) + " C"},
            {word("rp_cycles"), r->cycles >= 0 ? std::to_string(r->cycles) : "-"}, {word("rp_model"), r->model.empty() ? "-" : r->model}};
  } else if (inv != nullptr) {
    rows = {{word("rp_mode"), inv->mode.empty() ? "-" : word(std::string(mode_key(inv->mode)))}, {word("rp_grid"), number(inv->grid_v, 1) + " V  " + number(inv->grid_hz, 2) + " Hz"},
            {word("rp_output"), number(inv->out_v, 1) + " V  " + number(inv->out_w, 0) + " W"}, {word("rp_load"), number(inv->load_percent, 0) + " %"},
            {word("rp_pv"), number(inv->pv_v, 1) + " V  " + number(inv->pv_w, 0) + " W"}, {word("rp_battery"), number(inv->battery_v, 2) + " V  " + number(inv->battery_a, 1) + " A"},
            {word("temperature"), number(inv->temp_c, 1) + " C"}};
  }
  for (const auto& row : rows) {
    label(g_screen, x, y, 150, row.first, small_font(), 0x9FB0C7);
    label(g_screen, x + 150, y, 262, row.second, small_font(), 0xF1F5F9);
    y += 26;
  }
  return y;
}

void page_result() {
  const tester::Verdict verdict = overall();
  const std::size_t shown = std::min(g_module, g_evaluations.size() - 1);
  const tester::Evaluation& e = g_evaluations[shown];
  title(g_inverters ? word("tester_title_inverter") : word("tester_title_battery"));
  box(24, 60, 300, 140, verdict_colour(e.verdict), 12);
  label(g_screen, 36, 72, 276, word(std::string("vd_") + tester::verdict_key(e.verdict)), normal_font(), 0x0B1220);
  char score[24];
  std::snprintf(score, sizeof score, "%d / 100", e.score);
  label(g_screen, 36, 112, 276, score, normal_font(), 0x0B1220);
  label(g_screen, 36, 156, 276, tester::kProtocols[g_protocol].name, small_font(), 0x0B1220);
  // the modules of a stack, each with its own verdict
  if (g_evaluations.size() > 1) {
    const std::size_t shown = std::min<std::size_t>(g_evaluations.size(), 16);   // a stack holds sixteen at most
    const int pitch = std::min(74, 664 / static_cast<int>(shown));
    for (std::size_t i = 0; i < shown; ++i)
      button(340 + static_cast<int>(i) * pitch, 60, pitch - 4, 48, std::to_string(i + 1), kModuleBase + static_cast<int>(i), verdict_colour(g_evaluations[i].verdict), 0x0B1220);
    label(g_screen, 340, 116, 600, word("vd_" + std::string(tester::verdict_key(verdict))), small_font(), verdict_colour(verdict));
  }
  const int after_reading = reading_lines(580, 112);
  // why: the reasons, each with its value and its limit
  label(g_screen, 24, 214, 400, word("rp_reasons"), small_font(), 0x9FB0C7);
  int y = 244;
  int shown_lines = 0;
  for (const tester::Reason& r : e.reasons) {
    if (r.level == tester::Level::kInfo && r.key != "no_data" && r.key != "faults_unknown") continue;
    if (shown_lines >= 7) break;
    label(g_screen, 24, y, 556, tester::detail::reason_line(r, words()), small_font(), level_colour(r.level));
    y += 30;
    ++shown_lines;
  }
  if (shown_lines == 0) label(g_screen, 24, y, 556, word("rp_none"), small_font(), 0x22C55E);
  // the faults the unit itself lists
  const int faults_at = std::max(300, after_reading + 12);
  label(g_screen, 580, faults_at, 420, word("rp_faults"), small_font(), 0x9FB0C7);
  const std::vector<tester::Fault>* faults = g_session.has_inverter() ? &g_session.inverter().faults : g_session.batteries().empty() ? nullptr : &g_session.batteries()[std::min(g_module, g_session.batteries().size() - 1)].faults;
  int fy = faults_at + 30;
  if (faults != nullptr) {
    for (std::size_t i = 0; i < faults->size() && i < 6 && fy <= 496; ++i) {
      const tester::Fault& f = (*faults)[i];
      std::string line = word(std::string("ft_") + f.key);
      if (!f.raw.empty()) line += " (" + f.raw + ")";
      label(g_screen, 580, fy, 420, line, small_font(), severity_colour(f.severity));
      fy += 30;
    }
  }
  if (!g_saved.empty()) label(g_screen, 340, 490, 400, g_saved, small_font(), g_saved_ok ? 0x22C55E : 0xEF4444);
  button(24, 530, 300, 56, word("tester_report"), kShowReport);
  button(340, 530, 300, 56, word("tester_start"), kStart, 0x334155, 0xF1F5F9);
  button(700, 530, 300, 56, word("back"), kBackToSetup, 0x334155, 0xF1F5F9);
}

void page_failed() {
  title(g_inverters ? word("tester_title_inverter") : word("tester_title_battery"));
  box(24, 64, 976, 180, 0x162033, 10);
  label(g_screen, 44, 84, 936, word("tester_status_failed"), normal_font(), 0xEF4444);
  const std::string code = g_session.error();
  label(g_screen, 44, 130, 936, code.empty() ? "" : word("tester_err_" + code), normal_font(), 0xF1F5F9);
  label(g_screen, 44, 180, 936, word("tester_asked") + ": " + std::to_string(g_session.requests_sent()) + "   " + word("tester_attempt") + ": " + std::to_string(g_session.attempt() + 1) + "   (" + code + ")",
        small_font(), 0x9FB0C7);
  button(24, 530, 300, 56, word("back"), kBackToSetup, 0x334155, 0xF1F5F9);
  button(340, 530, 300, 56, word("tester_start"), kStart);
}

void page_report() {
  title(word("tester_report"));
  lv_obj_t* area = lv_obj_create(g_screen);
  lv_obj_remove_style_all(area);
  lv_obj_set_pos(area, 24, 60);
  lv_obj_set_size(area, 976, 450);
  lv_obj_set_style_bg_color(area, lv_color_hex(0x162033), 0);
  lv_obj_set_style_bg_opa(area, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(area, 10, 0);
  lv_obj_add_flag(area, LV_OBJ_FLAG_SCROLLABLE);
  paragraph(area, 14, 10, 940, g_report_text, small_font(), 0xF1F5F9);
  button(24, 530, 300, 56, word("back"), kBackToSetup, 0x334155, 0xF1F5F9);
  if (g_context.save) button(340, 530, 300, 56, word("tester_save"), kSaveReport);
  if (!g_saved.empty()) label(g_screen, 660, 544, 340, g_saved, small_font(), g_saved_ok ? 0x22C55E : 0xEF4444);
}

void build() {
  if (g_screen == nullptr) return;   // closed before a change was drawn
  g_status = nullptr;
  for (lv_obj_t*& list : g_list) list = nullptr;
  lv_obj_clean(g_screen);
  switch (g_stage) {
    case Stage::kWarning: page_warning(); break;
    case Stage::kSetup: page_setup(); break;
    case Stage::kRunning: page_running(); break;
    case Stage::kResult: if (g_evaluations.empty()) page_failed(); else page_result(); break;
    case Stage::kFailed: page_failed(); break;
    case Stage::kReport: page_report(); break;
  }
}

}  // namespace

const char* stage_name() {
  switch (g_stage) {
    case Stage::kWarning: return "warning";
    case Stage::kSetup: return "setup";
    case Stage::kRunning: return "running";
    case Stage::kResult: return "result";
    case Stage::kFailed: return "failed";
    case Stage::kReport: return "report";
  }
  return "";
}

void arm_now() {
  if (g_stage != Stage::kWarning) return;
  g_session.arm(true);
  g_stage = Stage::kSetup;
  later();
}

bool start_now(const std::string& protocol_key, int modbus_address) {
  for (std::size_t i = 0; i < tester::kProtocolCount; ++i) {
    if (protocol_key != tester::kProtocols[i].key) continue;
    g_protocol = i;
    g_inverters = tester::kProtocols[i].kind == tester::Kind::kInverter;
    choice::set_protocol(g_choice, tester::kProtocols[i].key);   // asked by key: the usual port and speed
    g_address = modbus_address <= 0 ? 0 : std::min(247, modbus_address);
    const bool started = begin_check();
    build();
    return started;
  }
  return false;
}

void pick_brand(const std::string& brand) {
  const std::vector<std::size_t> list = choice::models(kind(), brand);
  if (g_stage != Stage::kSetup || list.empty()) return;
  g_choice = choice::usual(list[0]);
  follow_choice();
  build();
}

void open_list(int row) {
  if (g_stage == Stage::kSetup && row >= 0 && row < kRows && g_list[row] != nullptr) lv_dropdown_open(g_list[row]);
}

void close() {
  if (g_screen == nullptr) return;
  for (lv_obj_t*& list : g_list) list = nullptr;
  g_session.stop();
  if (g_timer != nullptr) lv_timer_delete(g_timer);
  g_timer = nullptr;
  if (g_previous != nullptr) lv_screen_load(g_previous);
  lv_obj_delete(g_screen);
  g_screen = nullptr;
  g_status = nullptr;
  const std::function<void()> closed = g_context.closed;
  // everything a check held goes back to the heap: the readings, the bytes heard, the report and the hooks
  g_session = tester::Session();
  std::vector<tester::Evaluation>().swap(g_evaluations);
  std::string().swap(g_report_text);
  std::string().swap(g_saved);
  std::string().swap(g_when);
  g_thresholds = tester::Thresholds();
  g_context = Context();
  if (closed) closed();
}

void show(Context context, const std::string& asked, tester::Kind wanted) {
  g_context = std::move(context);
  g_language = 0;
  for (std::size_t i = 0; i < text::kLanguages.size(); ++i)
    if (text::kLanguages[i] == asked) g_language = i;
  g_stage = Stage::kWarning;   // the checker is off until the warning has been read
  g_session = tester::Session();
  g_evaluations.clear();
  g_module = 0;
  g_saved.clear();
  g_inverters = wanted == tester::Kind::kInverter;
  g_choice = choice::parse(wanted, g_context.load_choice ? g_context.load_choice(kind_name()) : std::string());
  follow_choice();
  if (g_screen == nullptr) {
    g_previous = lv_screen_active();
    g_screen = lv_obj_create(nullptr);
    lv_obj_remove_flag(g_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(g_screen, lv_color_hex(0x0B1220), 0);
  }
  build();
  lv_screen_load(g_screen);
  if (g_timer == nullptr) g_timer = lv_timer_create(tick, 20, nullptr);
}

}  // namespace armor::solarhmi::tester_ui
