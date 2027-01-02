// ARMOR-NODE-SOLAR-HMI - the screen, 1024 x 600 (LVGL 9). A header with the state of the link, five pages chosen at the bottom, and an overlay for the PIN pad and the question before an
// operation. An alarm is said with an icon and a word as well as with colour, and only its icon blinks (core/solar_view.hpp keeps it at two blinks a second or fewer).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "ui.hpp"

#include "emblem.hpp"
#include "flow_model.hpp"
#include "motion.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <utility>
#include <vector>

#include "alarm_text.hpp"
#include "cell_chart_model.hpp"
#include "chart_model.hpp"
#include "lvgl.h"
#include "screen_layout.hpp"
#include "screen_model.hpp"
#include "panel_console.hpp"
#include "radio_update.hpp"
#include "scan_ui.hpp"
#include "service_ui.hpp"
#include "screen_text.hpp"
#include "setup_choices.hpp"
#include "web_api.hpp"
#include "time_zones.hpp"
#include "wifi_fallback.hpp"
#include "voice_orders.hpp"
#include "notice_silence.hpp"

LV_FONT_DECLARE(solar_font_latin_s)
LV_FONT_DECLARE(solar_font_latin_m)
LV_FONT_DECLARE(solar_font_latin_l)
LV_FONT_DECLARE(solar_font_ja_s)
LV_FONT_DECLARE(solar_font_ja_m)
LV_FONT_DECLARE(solar_font_ja_l)
LV_FONT_DECLARE(solar_font_zh_s)
LV_FONT_DECLARE(solar_font_zh_m)
LV_FONT_DECLARE(solar_font_zh_l)
LV_FONT_DECLARE(solar_font_names_s)
LV_FONT_DECLARE(solar_font_names_m)

namespace armor::solarhmi::ui {
namespace {

bool g_search_backup = false;   // the network chosen from the search is the backup one
bool g_mic_test = false;
lv_obj_t* g_mic_bar = nullptr;
lv_obj_t* g_mic_text = nullptr;
void on_sound_test(lv_event_t*);
void on_mic_test(lv_event_t*);

constexpr int kWidth = 1024, kHeight = 600, kHeader = 56, kNav = 76;
constexpr int kContent = kHeight - kHeader - kNav;

constexpr std::uint32_t kBack = 0x0B1220, kPanel = 0x162033, kPanelHigh = 0x22304A, kInk = 0xF1F5F9, kSoft = 0x9FB0C7, kAccent = 0x38BDF8, kOk = 0x22C55E, kWarn = 0xF59E0B,
                        kAlarm = 0xEF4444, kSun = 0xFACC15, kOutline = 0x2A3B57;

enum class Size { kSmall, kNormal, kLarge };
enum class Overlay { kNone, kPin, kNewPin, kAsk, kNotice, kEdit, kNetworks, kOrderPort, kOrderSerial, kOrderPin, kOrder, kPassphrase, kSilenceAsk, kSilencePin };

std::function<State()> g_source;

// The fields of the settings: the key of the console, the word and whether it is a switch or a secret. Each section draws its own fields by their key (field_of).
struct SetupField {
  const char* key;
  const char* name;
  bool toggle, secret;
};
constexpr SetupField kSetupFields[] = {
    {"server.host", "host", false, false},           {"server.port", "port", false, false},          {"server.tls", "tls", true, false},
    {"server.fingerprint", "fingerprint", false, false}, {"server.user", "user", false, false},      {"server.password", "password", false, true},
    {"wifi.ssid", "wifi_name", false, false},        {"wifi.password", "wifi_password", false, true}, {"wifi", "wifi_switch", true, false},
    {"link", "link_switch", true, false},            {"pin", "pin_field", false, true},
    // the backup network and the public address of the server
    {"battery", "battery_switch", true, false},      {"battery.capacity", "battery_capacity", false, false}, {"battery.low", "battery_low", false, false},
    {"battery.calibration", "battery_calibration", false, false}, {"battery.curve", "battery_curve", false, false},
    {"sound", "sound_switch", true, false},          {"sound.voice", "voice_switch", true, false},    {"sound.volume", "sound_volume", false, false},
    // the options of the screen that are off by default
    {"voice.orders", "voice_orders_switch", true, false}, {"sound.repeat", "repeat_switch", true, false},  {"view.bank", "bank_switch", true, false},
    {"view.topology", "topology_switch", true, false},    {"alerts.silence", "silence_switch", true, false},
    {"wifi2.ssid", "wifi2_name", false, false},      {"wifi2.password", "wifi2_password", false, true},
    {"server.public", "public_switch", true, false}, {"server.public.host", "public_host", false, false}, {"server.public.port", "public_port", false, false},
    {"server.public.fingerprint", "public_fingerprint", false, false}, {"server.public.password", "public_password", false, true},
    // the switch-off of the screen, the daily look for updates, the clock, the guard of a frozen screen and the rescue network
    {"pin.unlock", "pin_unlock", false, false},
    {"screen.off", "screen_off", false, false},      {"update.check", "update_check", true, false},   {"time.zone", "time_zone", false, false},
    {"time.ntp", "time_server", false, false},   {"watchdog", "watchdog_guard", true, false},   {"rescue", "rescue_net", true, false},
    // the address of the cable and of the radio
    {"eth.dhcp", "ip_dhcp", true, false},            {"eth.ip", "ip_address", false, false},          {"eth.mask", "ip_mask", false, false},
    {"eth.gw", "ip_gateway", false, false},          {"eth.dns", "ip_dns", false, false},
    {"wifi.dhcp", "ip_dhcp", true, false},           {"wifi.ip", "ip_address", false, false},         {"wifi.mask", "ip_mask", false, false},
    {"wifi.gw", "ip_gateway", false, false},         {"wifi.dns", "ip_dns", false, false},
    // the web access
    {"web", "web_switch", true, false},              {"web.edit", "web_edit", true, false},          {"web.push", "web_push", true, false},          {"web.sources", "web_sources", false, false},
    {"web.user", "web_user", false, false},          {"web.password", "web_password", false, true},
    // an export to the card that carries the passwords, encrypted (core/config_backup.hpp)
    {"sd.passwords", "sdx_switch", true, false},
    // the CAN checker acknowledges what it hears (core/panel_config.hpp)
    {"can.ack", "canx_switch", true, false},
    // chosen from their lists, in cells of their own
    {"screen.brightness", "brightness", false, false},
    {"screen.animations", "animations", false, false},
    {"language", "language", false, false},
};
constexpr int kSetupFieldCount = static_cast<int>(sizeof(kSetupFields) / sizeof(kSetupFields[0]));
int g_field = 0;
lv_obj_t* g_typed = nullptr;
bool g_refused = false;
bool g_not_saved = false;   // the last setting changed could not be written to the flash
Actions g_actions;
State g_state;
// The drop-down lists of the page shown and the field each one sets. While one is open the page is not drawn again, or the list would go.
std::vector<std::pair<lv_obj_t*, int>> g_lists;
// The next state from the source; an answer the source did not copy again (snapshot_kept) is the one the screen already holds.
void take_state() {
  State next = g_source();
  if (next.snapshot_kept) {
    next.snapshot = std::move(g_state.snapshot);
    next.notices = std::move(g_state.notices);
  }
  next.snapshot_kept = false;
  g_state = std::move(next);
}
Page g_page = Page::kSummary;
Page g_about_back = Page::kSystem;   // where About goes back to: the System section, or the page the coverage icon was touched on
// The pages under Settings: its own, the six sections and the pages a section opens (About, the equipment firmware); the navigation bar lights Settings for all of them.
bool in_settings(Page page) {
  return page == Page::kSettings || page == Page::kNetwork || page == Page::kScreen || page == Page::kEquipment || page == Page::kCard || page == Page::kUpdates || page == Page::kSystem ||
         page == Page::kAbout || page == Page::kFirmware || page == Page::kFiles || page == Page::kImport || page == Page::kOrders;
}
std::size_t g_battery = 0;
int g_module = 1;
Overlay g_overlay = Overlay::kNone;
Operation g_operation = Operation::kOther;
bool g_pin_then_operation = false;   // the PIN of the screen was asked for a battery operation: once it is right, the operation goes on to its question
bool g_pin_then_page = false;        // the PIN (or the first PIN) was asked on the way to a page of the settings: once it is right, that page opens
Page g_after_pin = Page::kSettings;
std::string g_new_pin_first;         // the first PIN made on the glass, as typed the first time, until it is typed again
bool g_scroll_to_radio = false;      // the Updates section opens at the radio chip (from the warning of another major version)
std::string g_digits;
const char* g_notice = "";
std::uint32_t g_drawn_generation = 0;
// What is typed for an order, kept only until the step leaves.
std::string g_order_node, g_order_serial;
int g_order_port = 0;
bool g_order_second = false;   // typing the second step
std::string g_drawn_signature;
std::vector<lv_obj_t*> g_blinking;
lv_obj_t* g_header = nullptr;
lv_obj_t* g_content = nullptr;
lv_obj_t* g_nav = nullptr;
lv_obj_t* g_layer = nullptr;
lv_obj_t* g_clock = nullptr;   // the time in the header, drawn again every half second
lv_obj_t* g_demo_badge = nullptr;   // DEMO, on the top layer so that no page, list or overlay covers it

void rebuild();
void page_batteries();    // the pages that others fall back to
void page_inverters();

const lv_font_t* font_of(Size size) {
  const std::string_view language = text::effective_language(g_state.language);
  const int index = static_cast<int>(size);
  static const lv_font_t* const latin[] = {&solar_font_latin_s, &solar_font_latin_m, &solar_font_latin_l};
  static const lv_font_t* const japanese[] = {&solar_font_ja_s, &solar_font_ja_m, &solar_font_ja_l};
  static const lv_font_t* const chinese[] = {&solar_font_zh_s, &solar_font_zh_m, &solar_font_zh_l};
  if (language == "ja") return japanese[index];
  if (language == "zh") return chinese[index];
  return latin[index];
}

std::string word(std::string_view key) { return std::string(text::word(key, text::effective_language(g_state.language))); }
// A reason an update failed ("no_answer"), in the language of the screen when it has a text for it, else as the code it is.
std::string reason_word(const std::string& code) { return text::reason_text(code, text::effective_language(g_state.language)); }

std::uint32_t colour_of(Level level) { return level >= Level::kAlarm ? kAlarm : level == Level::kWarn ? kWarn : kOk; }
const char* symbol_of(Level level) { return level == Level::kFault ? LV_SYMBOL_CLOSE : level == Level::kAlarm ? LV_SYMBOL_BELL : level == Level::kWarn ? LV_SYMBOL_WARNING : LV_SYMBOL_OK; }

// ---- the building blocks ----
lv_obj_t* box(lv_obj_t* parent, int x, int y, int w, int h, std::uint32_t colour, int radius = 12) {
  lv_obj_t* object = lv_obj_create(parent);
  lv_obj_remove_style_all(object);
  lv_obj_set_pos(object, x, y);
  lv_obj_set_size(object, w, h);
  lv_obj_set_style_bg_color(object, lv_color_hex(colour), 0);
  lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(object, radius, 0);
  lv_obj_remove_flag(object, LV_OBJ_FLAG_SCROLLABLE);
  return object;
}

lv_obj_t* label(lv_obj_t* parent, int x, int y, int width, const std::string& text, Size size = Size::kNormal, std::uint32_t colour = kInk, lv_text_align_t align = LV_TEXT_ALIGN_LEFT) {
  lv_obj_t* object = lv_label_create(parent);
  lv_obj_set_pos(object, x, y);
  lv_obj_set_width(object, width);
  lv_obj_set_style_text_font(object, font_of(size), 0);
  lv_obj_set_style_text_color(object, lv_color_hex(colour), 0);
  lv_obj_set_style_text_align(object, align, 0);
  lv_label_set_long_mode(object, LV_LABEL_LONG_MODE_DOTS);
  lv_obj_set_height(object, lv_font_get_line_height(font_of(size)));
  lv_label_set_text(object, text.c_str());
  return object;
}

lv_obj_t* paragraph(lv_obj_t* parent, int x, int y, int width, const std::string& text, Size size, std::uint32_t colour) {
  lv_obj_t* object = label(parent, x, y, width, "", size, colour, LV_TEXT_ALIGN_CENTER);
  lv_label_set_long_mode(object, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_height(object, LV_SIZE_CONTENT);
  lv_label_set_text(object, text.c_str());
  return object;
}

// The mark of a level: its icon (the one thing that blinks, and only for an alarm) and its word.
void mark(lv_obj_t* parent, int x, int y, int width, Level level, bool with_word = true) {
  lv_obj_t* icon = lv_label_create(parent);
  lv_obj_set_pos(icon, x, y);
  lv_obj_set_style_text_font(icon, &lv_font_montserrat_24, 0);
  lv_obj_set_style_text_color(icon, lv_color_hex(colour_of(level)), 0);
  lv_label_set_text(icon, symbol_of(level));
  if (level == Level::kAlarm) g_blinking.push_back(icon);
  if (with_word) label(parent, x + 34, y + 2, width - 34, word(mark_of(level).word), Size::kSmall, colour_of(level));
}

lv_obj_t* button(lv_obj_t* parent, int x, int y, int w, int h, const std::string& text, std::uint32_t colour, lv_event_cb_t callback, std::intptr_t data, Size size = Size::kNormal,
                 std::uint32_t ink = kInk) {
  lv_obj_t* object = box(parent, x, y, w, h, colour);
  lv_obj_add_flag(object, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(object, callback, LV_EVENT_CLICKED, reinterpret_cast<void*>(data));
  lv_obj_set_style_bg_opa(object, LV_OPA_70, LV_STATE_PRESSED);
  const int line = lv_font_get_line_height(font_of(size));
  label(object, 6, (h - line) / 2, w - 12, text, size, ink, LV_TEXT_ALIGN_CENTER);
  return object;
}

void later() { lv_async_call([](void*) { rebuild(); }, nullptr); }
bool animations_on() { return !g_actions.value || g_actions.value("screen.animations") != "off"; }
void touched() {
  if (g_actions.touched) g_actions.touched();
}

// ---- events ----
void ask_pin_at_settings();
bool offer_pin();
void ask_pin_for(Page page);

void on_nav(lv_event_t* event) {
  touched();
  g_scroll_to_radio = false;
  g_page = static_cast<Page>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  ask_pin_at_settings();
  later();
}

void on_module(lv_event_t* event) {
  touched();
  const auto data = reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event));
  g_battery = static_cast<std::size_t>(data / 100);
  g_module = static_cast<int>(data % 100);
  g_page = Page::kDetail;
  later();
}

// ---- the charts page: the history of one stack, read from the server (GET /api/v1/panel/solar/history) ----
constexpr int kChartX = 84, kChartY = 118, kChartW = 916, kChartH = 236;   // where the chart is drawn on the page
constexpr std::uint32_t kPollHistoryMs = 30000;                            // how often a page that stays open reads the history again

ChartId g_chart = ChartId::kVoltage;
std::size_t g_range = 0;           // index into kRangeMinutes
ZoomState g_zoom;
History g_history;                 // the last history read, for the stack and range it says
std::uint32_t g_history_known = 0; // its generation, as the link numbered it
bool g_history_loading = false, g_history_failed = false;
LinkResult g_history_result = LinkResult::kOk;
std::uint32_t g_history_asked_ms = 0;
Plot g_plot;                       // what is drawn now, for the finger that reads a point
double g_cursor_fraction = -1;     // where the finger is on the chart, 0 to 1; -1: nowhere
lv_obj_t* g_chart_object = nullptr;
lv_obj_t* g_cursor_mark = nullptr;
lv_obj_t* g_cursor_label = nullptr;
bool g_history_dirty = false;      // a new reading or a failure came and the page has not been drawn since

int range_minutes() { return kRangeMinutes[g_range < kRangeMinutes.size() ? g_range : 0]; }

// What the charts page draws: a stack (g_battery) or an inverter (g_inverter).
bool g_history_inverter = false;
std::size_t g_inverter = 0;
bool g_history_bank = false;   // the charts of the whole bank (core/bank_history.hpp)
bool history_subject(std::string& node, std::string& device) {
  if (g_history_bank) {
    if (!g_state.view_bank || g_state.snapshot.batteries.empty()) return false;
    node.clear();
    device = kBankDevice;
    return true;
  }
  if (g_history_inverter) {
    if (g_inverter >= g_state.snapshot.inverters.size()) return false;
    node = g_state.snapshot.inverters[g_inverter].node;
    device = g_state.snapshot.inverters[g_inverter].device;
    return true;
  }
  if (g_battery >= g_state.snapshot.batteries.size()) return false;
  node = g_state.snapshot.batteries[g_battery].node;
  device = g_state.snapshot.batteries[g_battery].device;
  return true;
}

void ask_history_now() {
  std::string node, device;
  if (!g_actions.history_ask || !history_subject(node, device)) return;
  g_actions.history_ask(node, device, range_minutes());
  g_history_asked_ms = lv_tick_get();
  g_history_loading = true;
}

// Whether what is held is the history of the stack and range on the page: another stack or range is not shown under this title.
bool history_is_current() {
  std::string node, device;
  return history_subject(node, device) && g_history.node == node && g_history.device == device && g_history.minutes == range_minutes();
}

// Takes what the link has read since the last time; true when the page has to be drawn again.
bool take_history() {
  if (!g_actions.history_take) return false;
  HistoryReply reply = g_actions.history_take(g_history_known);
  bool changed = reply.loading != g_history_loading || reply.failed != g_history_failed || reply.result != g_history_result;
  g_history_loading = reply.loading;
  g_history_failed = reply.failed;
  g_history_result = reply.result;
  if (!reply.kept && reply.generation != g_history_known) {
    g_history = std::move(reply.history);
    g_history_known = reply.generation;
    changed = true;
  }
  return changed;
}

const char* history_error_key(LinkResult result) {
  switch (result) {
    case LinkResult::kNoServer: return "link_stale";
    case LinkResult::kSignIn: return "history_sign_in";
    case LinkResult::kNotAllowed: return "history_not_allowed";
    default: return "history_refused";
  }
}

std::string chart_value(const Reading& value, const ChartDef& def) { return value ? format_axis(*value, def.decimals) + " " + def.unit : std::string("--"); }

// What the finger reads: the time before the end of the window and the value of each series there. Moves the line over the chart without drawing the page again.
void show_cursor() {
  if (g_chart_object == nullptr || g_cursor_label == nullptr || g_cursor_mark == nullptr || g_cursor_fraction < 0) return;
  const ChartDef& def = chart_def(g_chart);
  const Cursor cursor = cursor_at(g_plot, g_cursor_fraction);
  std::string text = age_text(cursor.age_ms, word("chart_now")) + ":";
  for (std::size_t s = 0; s < def.series_count; ++s) text += "   " + word(def.series[s].word) + " " + chart_value(cursor.value[s], def);
  lv_label_set_text(g_cursor_label, text.c_str());
  lv_obj_set_x(g_cursor_mark, kChartX + static_cast<int>(g_cursor_fraction * (kChartW - 2)));
  lv_obj_remove_flag(g_cursor_mark, LV_OBJ_FLAG_HIDDEN);
}

void on_open_history(lv_event_t* event) {
  touched();
  g_battery = static_cast<std::size_t>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  g_history_inverter = false;
  g_history_bank = false;
  if (static_cast<std::size_t>(g_chart) >= kChartCount) g_chart = ChartId::kVoltage;
  g_page = Page::kHistory;
  g_zoom = ZoomState{};
  g_cursor_fraction = -1;
  ask_history_now();
  later();
}

void on_open_bank(lv_event_t*) {   // from the batteries page: the charts of all the stacks together
  touched();
  g_history_inverter = false;
  g_history_bank = true;
  if (static_cast<std::size_t>(g_chart) >= kChartCount) g_chart = ChartId::kVoltage;
  g_page = Page::kHistory;
  g_zoom = ZoomState{};
  g_cursor_fraction = -1;
  ask_history_now();
  later();
}

void on_open_history_of_module(lv_event_t*) {   // from the cells page: the stack that module belongs to
  touched();
  g_history_inverter = false;
  g_history_bank = false;
  if (static_cast<std::size_t>(g_chart) >= kChartCount) g_chart = ChartId::kVoltage;
  g_page = Page::kHistory;
  g_zoom = ZoomState{};
  g_cursor_fraction = -1;
  ask_history_now();
  later();
}

void on_chart_pick(lv_event_t* event) {
  touched();
  g_chart = static_cast<ChartId>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  g_cursor_fraction = -1;
  later();
}

void on_range(lv_event_t* event) {
  touched();
  const auto index = static_cast<std::size_t>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  g_range = index < kRangeMinutes.size() ? index : 0;
  g_zoom = ZoomState{};
  g_cursor_fraction = -1;
  ask_history_now();
  later();
}

void on_zoom(lv_event_t* event) {
  touched();
  switch (reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event))) {
    case 0: g_zoom = zoom_in(g_zoom); break;
    case 1: g_zoom = zoom_out(g_zoom); break;
    case 2: g_zoom = pan_older(g_zoom); break;
    default: g_zoom = pan_newer(g_zoom); break;
  }
  g_cursor_fraction = -1;
  later();
}

void on_chart_touch(lv_event_t*) {
  touched();
  lv_indev_t* indev = lv_indev_active();
  if (indev == nullptr || g_chart_object == nullptr) return;
  lv_point_t point;
  lv_indev_get_point(indev, &point);
  lv_area_t area;
  lv_obj_get_coords(g_chart_object, &area);
  const int width = area.x2 - area.x1;
  if (width <= 0) return;
  const double fraction = static_cast<double>(point.x - area.x1) / static_cast<double>(width);
  g_cursor_fraction = fraction < 0 ? 0 : fraction > 1 ? 1 : fraction;
  show_cursor();
}

void on_open_detail(lv_event_t*) {
  touched();
  g_page = Page::kDetail;
  later();
}

void on_back_detail(lv_event_t*) {
  touched();
  g_page = Page::kBatteries;
  later();
}

void on_detail_cells(lv_event_t*) {
  touched();
  g_page = Page::kCells;
  later();
}

// An inverter touched: all it says.
void on_open_inverter(lv_event_t* event) {
  touched();
  g_inverter = static_cast<std::size_t>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  g_page = Page::kInverterDetail;
  later();
}

void on_back_inverter(lv_event_t*) {
  touched();
  g_page = Page::kInverters;
  later();
}

void on_open_inverter_charts(lv_event_t*) {
  touched();
  g_history_inverter = true;
  g_history_bank = false;
  g_chart = ChartId::kInvPower;
  g_zoom = ZoomState{};
  g_cursor_fraction = -1;
  g_page = Page::kHistory;
  ask_history_now();
  later();
}
void on_back_inverter_charts(lv_event_t*) {
  touched();
  g_page = Page::kInverterDetail;
  later();
}

// ---- the charts of the cells: one small chart for each cell of one battery, read from the server (GET /api/v1/panel/solar/history with `module`) ----
constexpr int kCellTileW = 244, kCellTileH = 94, kCellTileGap = 8;   // four tiles side by side on the 1024 px screen; a fifth row and more scroll

CellHistory g_cells_history;            // the last history of the cells read, for the battery and range it says
std::uint32_t g_cells_known = 0;        // its generation, as the link numbered it
bool g_cells_loading = false, g_cells_failed = false;
LinkResult g_cells_result = LinkResult::kOk;
std::uint32_t g_cells_asked_ms = 0;

// The battery the cells page was opened for: the stack at g_battery and its module g_module.
bool cells_subject(std::string& node, std::string& device, int& module) {
  if (g_battery >= g_state.snapshot.batteries.size()) return false;
  node = g_state.snapshot.batteries[g_battery].node;
  device = g_state.snapshot.batteries[g_battery].device;
  module = g_module;
  return true;
}

void ask_cells_now() {
  std::string node, device;
  int module = 0;
  if (!g_actions.cell_history_ask || !cells_subject(node, device, module)) return;
  g_actions.cell_history_ask(node, device, module, range_minutes());
  g_cells_asked_ms = lv_tick_get();
  g_cells_loading = true;
}

// Whether what is held is the history of the battery and range on the page: another battery or range is not shown under this title.
bool cells_are_current() {
  std::string node, device;
  int module = 0;
  return cells_subject(node, device, module) && g_cells_history.node == node && g_cells_history.device == device && g_cells_history.module == module && g_cells_history.minutes == range_minutes();
}

// Takes what the link has read since the last time; true when the page has to be drawn again.
bool take_cells() {
  if (!g_actions.cell_history_take) return false;
  CellHistoryReply reply = g_actions.cell_history_take(g_cells_known);
  bool changed = reply.loading != g_cells_loading || reply.failed != g_cells_failed || reply.result != g_cells_result;
  g_cells_loading = reply.loading;
  g_cells_failed = reply.failed;
  g_cells_result = reply.result;
  if (!reply.kept && reply.generation != g_cells_known) {
    g_cells_history = std::move(reply.history);
    g_cells_known = reply.generation;
    changed = true;
  }
  return changed;
}

void on_open_cell_charts(lv_event_t*) {   // from the cells page: the cells of that battery
  touched();
  g_page = Page::kCellCharts;
  ask_cells_now();
  later();
}

void on_cells_range(lv_event_t* event) {
  touched();
  const auto index = static_cast<std::size_t>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  g_range = index < kRangeMinutes.size() ? index : 0;
  ask_cells_now();
  later();
}

void on_back_cell_charts(lv_event_t*) {
  touched();
  g_page = Page::kCells;
  later();
}

// ---- the energy page: what the server counted for the inverters (GET /api/v1/energy/history), by hour, by six hours or by day, as bars ----
constexpr int kEnergyLeft = 88, kEnergyTop = 246, kEnergyW = 920, kEnergyH = 160;

EnergyHistory g_energy_history;          // the last energy read, for the view it says
std::uint32_t g_energy_known = 0;        // its generation, as the link numbered it
bool g_energy_loading = false, g_energy_failed = false;
LinkResult g_energy_result = LinkResult::kOk;
std::uint32_t g_energy_asked_ms = 0;
std::size_t g_energy_view = 0;           // 0: the last day, 1: the last week, 2: the last month
std::size_t g_energy_tab = 0;            // the figure the bars show
Topology g_topology;                     // the last installation read
std::uint32_t g_topology_known = 0;
bool g_topology_loading = false, g_topology_failed = false;
LinkResult g_topology_result = LinkResult::kOk;
std::uint32_t g_topology_asked_ms = 0;

void ask_energy_now() {
  if (!g_actions.energy_ask) return;
  g_actions.energy_ask(static_cast<int>(g_energy_view));
  g_energy_asked_ms = lv_tick_get();
  g_energy_loading = true;
}

void ask_topology_now() {
  if (!g_actions.topology_ask) return;
  g_actions.topology_ask();
  g_topology_asked_ms = lv_tick_get();
  g_topology_loading = true;
}

bool take_topology() {
  if (!g_actions.topology_take) return false;
  TopologyReply reply = g_actions.topology_take(g_topology_known);
  bool changed = reply.loading != g_topology_loading || reply.failed != g_topology_failed || reply.result != g_topology_result;
  g_topology_loading = reply.loading;
  g_topology_failed = reply.failed;
  g_topology_result = reply.result;
  if (!reply.kept && reply.generation != g_topology_known) {
    g_topology = std::move(reply.topology);
    g_topology_known = reply.generation;
    changed = true;
  }
  return changed;
}

void on_open_topology(lv_event_t*) {
  touched();
  g_page = Page::kTopology;
  ask_topology_now();
  later();
}

bool energy_is_current() { return g_energy_history.range == static_cast<int>(g_energy_view); }

// Takes what the link has read since the last time; true when the page has to be drawn again.
bool take_energy() {
  if (!g_actions.energy_take) return false;
  EnergyReply reply = g_actions.energy_take(g_energy_known);
  bool changed = reply.loading != g_energy_loading || reply.failed != g_energy_failed || reply.result != g_energy_result;
  g_energy_loading = reply.loading;
  g_energy_failed = reply.failed;
  g_energy_result = reply.result;
  if (!reply.kept && reply.generation != g_energy_known) {
    g_energy_history = std::move(reply.history);
    g_energy_known = reply.generation;
    changed = true;
  }
  return changed;
}

void on_open_energy(lv_event_t*) {
  touched();
  g_page = Page::kEnergy;
  ask_energy_now();
  later();
}

void on_energy_view(lv_event_t* event) {
  touched();
  const auto index = static_cast<std::size_t>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  g_energy_view = index < kEnergyRangeCount ? index : 0;
  ask_energy_now();
  later();
}

void on_energy_tab(lv_event_t* event) {
  touched();
  const auto index = static_cast<std::size_t>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  g_energy_tab = index < kEnergyTabCount ? index : 0;
  later();
}

void on_back_energy(lv_event_t*) {
  touched();
  g_page = Page::kFlow;
  later();
}

WriteContext write_context(Operation operation) {
  WriteContext context;
  context.operation = operation;
  context.orders_on = g_state.orders_on;
  context.server_allows = g_state.server_allows;
  context.account_may = g_state.account_may;
  context.account_no_pin = g_state.account_no_pin;
  context.link = g_state.link;
  const bool known = g_battery < g_state.snapshot.batteries.size();
  context.device_stale = !known || g_state.snapshot.batteries[g_battery].stale;
  context.example = known && g_state.snapshot.batteries[g_battery].example;
  context.pin_session = g_state.pin_session;
  return context;
}

void on_operation(lv_event_t* event) {
  touched();
  const auto operation = static_cast<Operation>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  if (operation != Operation::kCheck && g_state.battery_order.phase != order::Phase::kIdle && g_state.battery_order.phase != order::Phase::kFinished) {
    g_overlay = Overlay::kOrder;
    later();
    return;
  }
  const WriteBlock block = first_block(write_context(operation));
  g_operation = operation;
  if (block == WriteBlock::kNoPin) {
    g_digits.clear();
    g_notice = "";
    g_pin_then_operation = true;
    g_overlay = Overlay::kPin;
  } else if (block == WriteBlock::kNotConfirmed) {
    g_overlay = Overlay::kAsk;
  } else {
    g_notice = block_key(block);
    g_overlay = Overlay::kNotice;
  }
  later();
}

void on_key(lv_event_t* event) {
  touched();
  const auto key = static_cast<int>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  if (key >= 0 && key <= 9) {
    if (g_digits.size() < PinPolicy{}.max_digits) g_digits.push_back(static_cast<char>('0' + key));
  } else if (key == 10) {
    g_digits.clear();
  } else if (key == 12) {
    g_digits.clear();
    g_pin_then_operation = false;
    g_pin_then_page = false;
    g_scroll_to_radio = false;
    g_overlay = Overlay::kNone;
  } else {
    const PinResult result = g_actions.unlock ? g_actions.unlock(g_digits) : PinResult::kNotSet;
    g_digits.clear();
    if (result == PinResult::kOk) {
      g_overlay = Overlay::kNone;
      if (g_pin_then_page) {   // on the way to a page of the settings: it opens now
        g_pin_then_page = false;
        g_page = g_after_pin;
        take_state();
      }
      if (g_pin_then_operation) {   // before, the pad just closed and the operation had to be pressed again
        g_pin_then_operation = false;
        take_state();
        WriteContext context = write_context(g_operation);
        context.pin_session = true;   // just opened, even if the state read has not caught up yet
        const WriteBlock block = first_block(context);
        if (block == WriteBlock::kNotConfirmed) {
          g_overlay = Overlay::kAsk;
        } else if (block != WriteBlock::kNone) {
          g_notice = block_key(block);
          g_overlay = Overlay::kNotice;
        }
      }
    } else {
      g_notice = result == PinResult::kLocked ? "pin_locked" : result == PinResult::kNotSet ? "pin_none" : "pin_wrong";
    }
  }
  later();
}

// ---- the order to a battery: port, serial number, PIN of the account; then the second step with the serial number and the PIN again ----
void forget_typed() {
  order::wipe(g_digits);
  order::wipe(g_order_serial);
}

// A step could not be handed over: nothing was sent.
void order_not_taken() {
  forget_typed();
  g_notice = "order_not_sent";
  g_overlay = Overlay::kNotice;
}

void leave_order() {
  forget_typed();
  g_overlay = Overlay::kNone;
  if (g_actions.order_dismiss) g_actions.order_dismiss();
}

// The port and the serial number of the module shown, when the server gives both: the order then asks only for the PIN.
bool known_target(int& port, std::string& serial) {
  if (g_battery >= g_state.snapshot.batteries.size()) return false;
  for (const Module& module : g_state.snapshot.batteries[g_battery].stack) {
    if (module.n != g_module) continue;
    if (!order::port_ok(module.console_port) || !order::serial_ok(module.serial)) return false;
    port = module.console_port;
    serial = module.serial;
    return true;
  }
  return false;
}

void on_answer(lv_event_t* event) {
  touched();
  const bool yes = reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)) == 1;
  g_overlay = Overlay::kNone;
  if (yes && g_battery < g_state.snapshot.batteries.size()) {
    WriteContext context = write_context(g_operation);
    context.confirmed = true;
    const WriteBlock block = first_block(context);   // asked again: the answer may have come in while the question was open
    if (block != WriteBlock::kNone) {
      g_notice = block_key(block);
      g_overlay = Overlay::kNotice;
    } else if (g_operation == Operation::kCheck) {   // nothing is sent: the link reads every battery again by itself
      g_notice = "check_reading";
      g_overlay = Overlay::kNotice;
    } else if (service_ui::blocked(g_state.snapshot.batteries[g_battery].node, g_state.snapshot.batteries[g_battery].device)) {
      g_notice = "sv_blocked";   // a service session is open on this group: no order to its batteries meanwhile
      g_overlay = Overlay::kNotice;
    } else if (!g_actions.order_start) {
      order_not_taken();
    } else {
      forget_typed();
      g_order_node = g_state.snapshot.batteries[g_battery].node;
      g_order_port = 0;
      g_order_second = false;
      g_notice = "";
      g_overlay = known_target(g_order_port, g_order_serial) ? Overlay::kOrderPin : Overlay::kOrderPort;   // nothing to type but the PIN when the server says both
    }
  }
  later();
}

// The keypad of the port and of the PIN of the account.
void on_order_key(lv_event_t* event) {
  touched();
  const auto key = static_cast<int>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  const bool port = g_overlay == Overlay::kOrderPort;
  if (key >= 0 && key <= 9) {
    if (g_digits.size() < (port ? 2u : 10u)) g_digits.push_back(static_cast<char>('0' + key));
  } else if (key == 10) {
    order::wipe(g_digits);
  } else if (key == 12) {
    leave_order();
  } else if (port) {
    const int number = std::atoi(g_digits.c_str());
    order::wipe(g_digits);
    if (order::port_ok(number)) {
      g_order_port = number;
      g_notice = "";
      g_overlay = Overlay::kOrderSerial;
    } else {
      g_notice = "order_port_bad";
    }
  } else if (!order::pin_ok(g_digits)) {
    order::wipe(g_digits);
    g_notice = "pin_wrong";
  } else {
    const bool taken = g_order_second ? g_actions.order_execute && g_actions.order_execute(g_order_serial, g_digits)
                                      : g_actions.order_start && g_actions.order_start(g_order_node, g_order_port, g_order_serial, g_digits,
                                                                          g_operation == Operation::kClearFaults ? order::kClearFaults : order::kOperation);
    if (taken) {
      forget_typed();
      take_state();
      g_overlay = Overlay::kOrder;
    } else {
      order_not_taken();
    }
  }
  later();
}

void on_order_serial(lv_event_t* event) {
  touched();
  if (lv_event_get_code(event) == LV_EVENT_CANCEL || g_typed == nullptr) {
    leave_order();
  } else {
    const std::string typed = lv_textarea_get_text(g_typed);
    if (order::serial_ok(typed)) {
      g_order_serial = typed;
      g_digits.clear();
      g_notice = "";
      g_overlay = Overlay::kOrderPin;
    } else {
      g_notice = "value_refused";
    }
  }
  later();
}

// 0 leave (an order before its second step is dropped, a finished one forgotten, a sent one goes on), 1 the second step
void on_order_button(lv_event_t* event) {
  touched();
  if (reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)) == 1) {
    forget_typed();
    g_order_second = true;
    g_notice = "";
    int port = 0;
    g_overlay = known_target(port, g_order_serial) && port == g_state.battery_order.port ? Overlay::kOrderPin : Overlay::kOrderSerial;
  } else {
    leave_order();
  }
  later();
}

void on_close(lv_event_t*) {
  touched();
  g_overlay = Overlay::kNone;
  later();
}

void on_lock(lv_event_t*) {
  if (g_actions.lock) g_actions.lock();
  later();
}

void on_about(lv_event_t*) {
  touched();
  g_about_back = Page::kSystem;
  g_page = Page::kAbout;
  later();
}

void on_orders_history(lv_event_t*) {   // the history of the orders opens from the Equipment section (behind the PIN session)
  touched();
  g_page = Page::kOrders;
  later();
}

void on_about_back(lv_event_t*) {   // About opens from the System section or from the coverage icon, and goes back to where it was opened
  touched();
  g_page = g_about_back;
  g_about_back = Page::kSystem;
  later();
}

void on_diagnostics(lv_event_t*) {
  touched();
  if (g_actions.diagnostics) g_actions.diagnostics();
}

void on_tester(lv_event_t* event) {
  touched();
  if (g_actions.tester) g_actions.tester(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)) == 1);
}

// The view that reads a battery label (main/scan_ui.cpp): a battery of this screen opens its page; Cancel comes back here.
void scan_label() {
  if (!g_actions.camera_start) return;
  scan_ui::Context context;
  context.start = g_actions.camera_start;
  context.stop = g_actions.camera_stop;
  context.state = g_actions.camera_state;
  context.picture = g_actions.camera_picture;
  context.text = g_actions.camera_text;
  context.batteries = [] { return g_state.snapshot.batteries; };
  context.found = [](std::size_t battery, int module) { show(Page::kCells, battery, module); };
  context.simulated = g_actions.camera_simulated;
  scan_ui::show(std::move(context), g_state.language);
}

// The battery service view (main/service_ui.cpp): the open sessions and the groups, the opening of a session and the assistant of each one.
void service_open() { service_ui::show(g_state.language); }

void on_service_open(lv_event_t*) {
  touched();
  lv_async_call([](void*) { service_open(); }, nullptr);
}

void on_scan(lv_event_t*) {
  touched();
  lv_async_call([](void*) { scan_label(); }, nullptr);   // not from inside the event of a button of the page it leaves
}

void on_back(lv_event_t*) {
  touched();
  g_page = Page::kBatteries;
  later();
}

// ---- the setup by touch ----
bool may_set_up() { return g_actions.value && g_actions.apply && setup_allowed(g_state.pin_set, g_state.pin_session, g_state.configured); }

// A server set up and no PIN: the settings are closed and the first PIN is made on the glass (core/panel_console.hpp offer_new_pin).
void on_not_saved_seen(lv_event_t*) {
  g_not_saved = false;
  later();
}

// One setting changed from the screen. When it could not be written the page says so.
bool apply_setting_value(const std::string& key, const std::string& value) {
  const bool ok = g_actions.apply(key, value);
  g_not_saved = !ok && g_actions.save_failed && g_actions.save_failed();
  return ok;
}
bool offer_pin() { return g_actions.apply && offer_new_pin(g_state.pin_set, g_state.pin_session, g_state.configured); }

// Asks for the PIN on the way to a page of the settings: the pad when the screen has a PIN, the first PIN (typed twice) when it has none. Once it is right the page opens.
void ask_pin_for(Page page) {
  g_digits.clear();
  order::wipe(g_new_pin_first);
  g_notice = "";
  g_pin_then_operation = false;
  g_pin_then_page = true;
  g_after_pin = page;
  g_overlay = g_state.pin_set ? Overlay::kPin : Overlay::kNewPin;
}

// The menu of the settings asks for the PIN (or the first one, when a server is set up and there is none); the sections do not ask again while the session is open.
void ask_pin_at_settings() {
  if (g_page != Page::kSettings) return;
  if (offer_pin() || (g_actions.unlock && ask_pin_on_settings(g_state.pin_set, g_state.pin_session))) ask_pin_for(Page::kSettings);
}

// The PIN pad, from a section whose settings are closed: once the PIN is right the section is drawn again with them. Without a PIN set, the first PIN is made here.
void on_unlock(lv_event_t*) {
  touched();
  if (!may_set_up() && (g_state.pin_set || offer_pin())) ask_pin_for(g_page);
  later();
}

// The keys of the first PIN: typed once, then again; both the same and as long as every PIN, it is set the way the PIN row and the console set it, and its session opens.
void on_new_key(lv_event_t* event) {
  touched();
  const auto key = static_cast<int>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  if (key >= 0 && key <= 9) {
    if (g_digits.size() < PinPolicy{}.max_digits) g_digits.push_back(static_cast<char>('0' + key));
  } else if (key == 10) {
    order::wipe(g_digits);
  } else if (key == 12) {
    order::wipe(g_digits);
    order::wipe(g_new_pin_first);
    g_notice = "";
    g_pin_then_page = false;
    g_scroll_to_radio = false;
    g_overlay = Overlay::kNone;
  } else if (g_new_pin_first.empty()) {
    if (check_new_pin(g_digits, g_digits) == NewPin::kBadFormat) {
      g_notice = "new_pin_rule";
    } else {
      g_new_pin_first = g_digits;
      g_notice = "";
    }
    order::wipe(g_digits);
  } else {
    const NewPin checked = check_new_pin(g_new_pin_first, g_digits);
    const bool set = checked == NewPin::kOk && g_actions.apply && g_actions.apply("pin", g_digits);
    order::wipe(g_digits);
    order::wipe(g_new_pin_first);
    if (!set) {
      g_notice = checked == NewPin::kOk ? "value_refused" : "new_pin_differs";
    } else {
      g_notice = "";
      g_overlay = Overlay::kNone;
      take_state();
      if (g_pin_then_page) {
        g_pin_then_page = false;
        g_page = g_after_pin;
      }
    }
  }
  later();
}

// ---- the search of Wi-Fi networks ----
std::vector<WifiNetwork> g_networks;
bool g_searching = false;

// Looks for the networks once the "searching" message is on the glass (the search blocks for a few seconds).
void scan_now(lv_timer_t*) {
  g_networks = g_actions.wifi_scan ? g_actions.wifi_scan() : std::vector<WifiNetwork>{};
  g_searching = false;
  if (g_overlay == Overlay::kNetworks) rebuild();
}

// The search made by another task: ask every 200 ms whether it has answered; give up after 15 s so that the page never waits for ever (the page then shows no networks and a new search can be made).
constexpr int kScanGiveUpPolls = 75;
int g_scan_waited = 0;
void poll_scan(lv_timer_t* timer) {
  std::vector<WifiNetwork> found;
  const bool done = g_actions.wifi_scan_take && g_actions.wifi_scan_take(found);
  if (!done && ++g_scan_waited < kScanGiveUpPolls) return;
  if (done) {
    g_networks = std::move(found);
  } else if (g_actions.wifi_scan_cancel) {
    g_actions.wifi_scan_cancel();
  }
  g_searching = false;
  lv_timer_delete(timer);
  if (g_overlay == Overlay::kNetworks) rebuild();
}

void start_search() {
  touched();
  if (!may_set_up() || !g_actions.wifi_scan) return;
  g_networks.clear();
  g_searching = true;
  g_overlay = Overlay::kNetworks;
  rebuild();
  if (g_actions.wifi_scan_begin && g_actions.wifi_scan_take) {
    if (g_actions.wifi_scan_begin()) {
      g_scan_waited = 0;
      lv_timer_create(poll_scan, 200, nullptr);
    } else {
      g_searching = false;   // a search is still running: the page shows what it has
      rebuild();
    }
    return;
  }
  lv_timer_t* timer = lv_timer_create(scan_now, 80, nullptr);
  lv_timer_set_repeat_count(timer, 1);
}

int field_of(const char* key) {
  for (int i = 0; i < kSetupFieldCount; ++i)
    if (std::string_view(kSetupFields[i].key) == key) return i;
  return 0;
}

// A network was touched: its name is kept and, when it asks for one, the keyboard of its password opens.
void on_network(lv_event_t* event) {
  touched();
  const auto index = static_cast<int>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  if (!may_set_up() || index < 0 || index >= static_cast<int>(g_networks.size())) return;
  const WifiNetwork network = g_networks[static_cast<std::size_t>(index)];
  const char* name = g_search_backup ? "wifi2.ssid" : "wifi.ssid";
  const char* password = g_search_backup ? "wifi2.password" : "wifi.password";
  if (!apply_setting_value(name, network.ssid)) return;
  if (!g_search_backup) g_actions.apply("wifi", "on");
  if (network.secure) {
    g_field = field_of(password);
    g_refused = false;
    g_overlay = Overlay::kEdit;
  } else {
    g_actions.apply(password, "");
    g_overlay = Overlay::kNone;
  }
  later();
}

void on_networks_close(lv_event_t*) {
  touched();
  g_overlay = Overlay::kNone;
  later();
}

void on_search_again(lv_event_t*) { start_search(); }

// The cell of the Network section that is not a field: its code goes in the data of the button, above every index of a field.
constexpr int kSearchCell = 1002, kSearchBackupCell = 1003;

void on_field(lv_event_t* event) {
  touched();
  const auto index = static_cast<int>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  if (!may_set_up()) return;
  if (index == kSearchCell || index == kSearchBackupCell) {   // the search of Wi-Fi networks
    g_search_backup = index == kSearchBackupCell;
    start_search();
    return;
  }
  if (index < 0 || index >= kSetupFieldCount) {
    return;
  } else if (kSetupFields[index].toggle) {
    apply_setting_value(kSetupFields[index].key, g_actions.value(kSetupFields[index].key) == "on" ? "off" : "on");
  } else {
    g_field = index;
    g_refused = false;
    g_overlay = Overlay::kEdit;
  }
  later();
}

// ---- the settings with known values: a drop-down list each (core/setup_choices.hpp) ----
std::string current_value(std::string_view key) {
  if (key == "language") return std::string(text::effective_language(g_state.language));
  return g_actions.value(std::string(key));
}

bool list_open() {
  for (const auto& [list, field] : g_lists)
    if (lv_dropdown_is_open(list)) return true;
  return false;
}

// An item was chosen: applied like a typed value; the item after the last opens the keyboard.
void on_choice(lv_event_t* event) {
  touched();
  const auto index = static_cast<int>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  if (!may_set_up() || index < 0 || index >= kSetupFieldCount) return;
  const std::string key = kSetupFields[index].key;
  const choices::List offered = choices::of(key, current_value(key));
  const std::size_t chosen = lv_dropdown_get_selected(static_cast<lv_obj_t*>(lv_event_get_target(event)));
  if (offered.manual && chosen == offered.items.size()) {
    g_field = index;
    g_refused = false;
    g_overlay = Overlay::kEdit;
  } else if (chosen < offered.items.size() && chosen != offered.selected) {
    const std::string value = offered.items[chosen].value;
    if (apply_setting_value(key, value) && key == "language") g_state.language = value;
  }
  later();
}

// The drop-down of one field. `language` names every language in its own letters, which only the font of the names has all of.
void choice_list(lv_obj_t* parent, int x, int y, int w, int h, int index) {
  const std::string_view key = kSetupFields[index].key;
  const choices::List offered = choices::of(key, current_value(key));
  std::string options;
  for (const choices::Choice& item : offered.items) {
    if (!options.empty()) options += '\n';
    options += item.word.empty() ? item.text : word(item.word);
  }
  if (offered.manual) options += "\n" + word("choice_other");
  const lv_font_t* font = key == "language" ? &solar_font_names_s : font_of(Size::kSmall);
  lv_obj_t* list = lv_dropdown_create(parent);
  lv_obj_set_pos(list, x, y);
  lv_obj_set_size(list, w, h);
  lv_dropdown_set_options(list, options.c_str());
  lv_dropdown_set_selected(list, static_cast<std::uint32_t>(offered.selected));
  lv_obj_set_style_text_font(list, font, 0);
  lv_obj_set_style_text_font(list, &lv_font_montserrat_14, LV_PART_INDICATOR);
  lv_obj_set_style_text_color(list, lv_color_hex(kInk), 0);
  lv_obj_set_style_bg_color(list, lv_color_hex(kPanelHigh), 0);
  lv_obj_set_style_border_color(list, lv_color_hex(kOutline), 0);
  lv_obj_set_style_border_width(list, 1, 0);
  lv_obj_set_style_radius(list, 10, 0);
  lv_obj_set_style_pad_ver(list, (h - lv_font_get_line_height(font)) / 2, 0);
  lv_obj_set_style_pad_hor(list, 10, 0);
  lv_obj_t* open = lv_dropdown_get_list(list);
  lv_obj_set_style_text_font(open, font, 0);
  lv_obj_set_style_text_line_space(open, 24, 0);   // lines a finger can hit
  lv_obj_set_style_text_color(open, lv_color_hex(kInk), 0);
  lv_obj_set_style_bg_color(open, lv_color_hex(kPanel), 0);
  lv_obj_set_style_border_color(open, lv_color_hex(kAccent), 0);
  lv_obj_set_style_max_height(open, 300, 0);
  lv_obj_add_event_cb(list, [](lv_event_t*) { touched(); }, LV_EVENT_CLICKED, nullptr);
  lv_obj_add_event_cb(list, on_choice, LV_EVENT_VALUE_CHANGED, reinterpret_cast<void*>(static_cast<std::intptr_t>(index)));
  g_lists.emplace_back(list, index);
}

// A row of a field with a list: its name on the left, the list from `at` to the end of the row.
void choice_row(lv_obj_t* parent, int x, int y, int w, int h, int at, const std::string& name, int index) {
  lv_obj_t* cell = box(parent, x, y, w, h, kBack);   // set into the card of its group, as every field is
  label(cell, 12, (h - lv_font_get_line_height(font_of(Size::kSmall))) / 2, at - 18, name, Size::kSmall, kSoft);
  choice_list(cell, at, 2, w - at - 2, h - 4, index);
}

bool has_list(int index) { return static_cast<bool>(choices::of(kSetupFields[index].key, current_value(kSetupFields[index].key))); }

void on_typed(lv_event_t* event) {
  touched();
  if (lv_event_get_code(event) == LV_EVENT_READY && g_typed != nullptr) {
    const std::string value = lv_textarea_get_text(g_typed);
    // an untouched secret is left as it was
    if (!(kSetupFields[g_field].secret && value.empty()) && !apply_setting_value(kSetupFields[g_field].key, value)) {
      g_refused = true;
      later();
      return;
    }
  }
  g_overlay = Overlay::kNone;
  later();
}

void on_restart(lv_event_t*) {
  if (may_set_up() && g_actions.restart) g_actions.restart();
}

void on_demo(lv_event_t*) {
  touched();
  if (!may_set_up() || !g_actions.value || !g_actions.apply) return;
  g_actions.apply("demo", g_actions.value("demo") == "on" ? "off" : "on");
  later();
}

void on_sd(lv_event_t*) {
  touched();
  if (!may_set_up() || !g_actions.value || !g_actions.apply) return;
  g_actions.apply("sdcard", g_actions.value("sdcard") == "on" ? "off" : "on");
  later();
}

void on_service_switch(lv_event_t*) {
  touched();
  if (!may_set_up() || !g_actions.value || !g_actions.apply) return;
  g_actions.apply("service", g_actions.value("service") == "on" ? "off" : "on");
  later();
}

void on_service_admin(lv_event_t*) {
  touched();
  if (!may_set_up() || !g_actions.value || !g_actions.apply) return;
  g_actions.apply("service.admin", g_actions.value("service.admin") == "on" ? "off" : "on");
  later();
}

// Asks GitHub for the latest release, now, because a person touched the button. Nothing is installed.
void on_update_check(lv_event_t*) {
  touched();
  if (!may_set_up() || !g_actions.update_check_now) return;
  g_actions.update_check_now();
  take_state();
  later();
}

// A first touch on the button of the update arms it, a second one (within the page) installs: an installation restarts the screen.
bool g_update_armed = false;
// the firmware of the ARMOR server and of the microSD card: an install waits for a second touch
bool g_server_armed = false;
int g_card_armed = -1;
std::vector<std::string> g_card_images;
std::string g_card_said;   // why the card was not read or the image not taken
bool g_card_looked = false;

void on_server_fw(lv_event_t* event) {
  touched();
  const bool install = lv_event_get_user_data(event) != nullptr;
  if (!may_set_up()) return;
  if (install && !g_server_armed) {
    g_server_armed = true;
  } else {
    g_server_armed = false;
    if (install && g_actions.server_fw_install) g_actions.server_fw_install();
    if (!install && g_actions.server_fw_look) g_actions.server_fw_look();
  }
  later();
}

void on_card_images(lv_event_t*) {
  touched();
  if (!may_set_up() || !g_actions.card_images) return;
  g_card_armed = -1;
  g_card_said = g_actions.card_images(g_card_images);
  g_card_looked = true;
  later();
}

void on_card_image(lv_event_t* event) {
  touched();
  const int which = static_cast<int>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  if (!may_set_up() || !g_actions.card_install || which < 0 || which >= static_cast<int>(g_card_images.size())) return;
  if (g_card_armed != which) {
    g_card_armed = which;
  } else {
    g_card_armed = -1;
    g_card_said = g_actions.card_install(g_card_images[static_cast<std::size_t>(which)]);
  }
  later();
}

void on_update(lv_event_t*) {
  touched();
  if (!may_set_up() || !g_actions.update_install) return;
  if (!g_update_armed) { g_update_armed = true; later(); return; }
  g_update_armed = false;
  g_actions.update_install();
  later();
}

// The switch of the orders to a battery: only with the PIN session open, never from the console nor from a browser.
void on_orders_switch(lv_event_t*) {
  touched();
  if (!g_actions.orders_switch) return;
  if ((!g_state.orders_on && !g_state.pin_session) || !g_actions.orders_switch(!g_state.orders_on)) {
    g_notice = g_actions.save_failed && g_actions.save_failed() ? "not_saved" : "orders_need_pin";
    g_overlay = Overlay::kNotice;
  }
  take_state();
  later();
}

// The networks found: one row each, the strongest first. A touch on a row chooses it.
void draw_networks() {
  label(g_layer, 20, 14, 984, word("networks_title"), Size::kNormal, kInk);
  if (g_searching) {
    paragraph(g_layer, 60, 240, 904, word("networks_searching"), Size::kNormal, kSoft);
  } else if (g_networks.empty()) {
    paragraph(g_layer, 60, 220, 904, word("networks_none"), Size::kNormal, kWarn);
  }
  const int shown = static_cast<int>(g_networks.size() > 8 ? 8 : g_networks.size());
  for (int i = 0; i < shown; ++i) {
    const WifiNetwork& network = g_networks[static_cast<std::size_t>(i)];
    const int y = 62 + i * 56;
    lv_obj_t* row = button(g_layer, 20, y, 984, 50, "", kPanel, on_network, i);
    const std::uint32_t strength = network.rssi >= -60 ? kOk : network.rssi >= -75 ? kWarn : kAlarm;
    lv_obj_t* icon = lv_label_create(row);
    lv_obj_set_pos(icon, 14, 12);
    lv_obj_set_style_text_font(icon, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(icon, lv_color_hex(strength), 0);
    lv_label_set_text(icon, LV_SYMBOL_WIFI);
    label(row, 60, 14, 560, network.ssid, Size::kSmall, kInk);
    label(row, 640, 14, 200, word(network.secure ? "network_secured" : "network_open"), Size::kSmall, kSoft);
    label(row, 850, 14, 120, std::to_string(network.rssi) + " dBm", Size::kSmall, strength, LV_TEXT_ALIGN_RIGHT);
  }
  button(g_layer, 20, 526, 480, 56, word("search_networks"), kPanelHigh, on_search_again, 0, Size::kSmall, kAccent);
  button(g_layer, 524, 526, 480, 56, word("cancel"), kPanelHigh, on_networks_close, 0, Size::kSmall);
}

// The keyboard over everything: one field at a time. The symbols of the keys come from the built-in font.
// The eye of the keyboard: shows what is being typed in a secret field, or hides it again.
void on_reveal(lv_event_t* event) {
  touched();
  if (g_typed == nullptr) return;
  const bool hidden = lv_textarea_get_password_mode(g_typed);
  lv_textarea_set_password_mode(g_typed, !hidden);
  lv_label_set_text(static_cast<lv_obj_t*>(lv_event_get_user_data(event)), hidden ? LV_SYMBOL_EYE_CLOSE : LV_SYMBOL_EYE_OPEN);
}

void draw_edit() {
  const SetupField& field = kSetupFields[g_field];
  const std::string_view key = field.key;
  // the fields of an address say which interface they are for
  const std::string side = key.substr(0, 4) == "eth." ? "Ethernet: " : key.substr(0, 5) == "wifi." && key != "wifi.ssid" && key != "wifi.password" ? "Wi-Fi: " : "";
  const std::string rule = key == "web.password" ? " " + word("web_password_rule") : std::string();
  label(g_layer, 20, 20, 984, g_refused ? (g_not_saved ? word("not_saved") : word("value_refused") + rule) : side + word(field.name), Size::kNormal, g_refused ? kWarn : kInk);
  g_typed = lv_textarea_create(g_layer);
  lv_obj_set_pos(g_typed, 20, 70);
  lv_obj_set_size(g_typed, field.secret ? 880 : 984, 60);
  if (field.secret) {
    lv_obj_t* eye = box(g_layer, 914, 70, 90, 60, kPanelHigh);
    lv_obj_add_flag(eye, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t* icon = lv_label_create(eye);
    lv_obj_set_style_text_font(icon, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(icon, lv_color_hex(kInk), 0);
    lv_label_set_text(icon, LV_SYMBOL_EYE_OPEN);
    lv_obj_center(icon);
    lv_obj_add_event_cb(eye, on_reveal, LV_EVENT_CLICKED, icon);
  }
  lv_obj_set_style_text_font(g_typed, &lv_font_montserrat_24, 0);
  lv_textarea_set_one_line(g_typed, true);
  lv_textarea_set_password_mode(g_typed, field.secret);
  lv_textarea_set_max_length(g_typed, 128);
  if (!field.secret) lv_textarea_set_text(g_typed, g_actions.value(field.key).c_str());
  lv_obj_t* keyboard = lv_keyboard_create(g_layer);
  lv_obj_set_size(keyboard, kWidth, 360);
  lv_obj_align(keyboard, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_obj_set_style_text_font(keyboard, &lv_font_montserrat_24, 0);
  lv_keyboard_set_textarea(keyboard, g_typed);
  if (std::string_view(field.key) == "pin") lv_keyboard_set_mode(keyboard, LV_KEYBOARD_MODE_NUMBER);   // a PIN is digits
  lv_obj_add_event_cb(keyboard, [](lv_event_t*) { touched(); }, LV_EVENT_VALUE_CHANGED, nullptr);   // typing keeps the PIN session open
  lv_obj_add_event_cb(keyboard, on_typed, LV_EVENT_READY, nullptr);
  lv_obj_add_event_cb(keyboard, on_typed, LV_EVENT_CANCEL, nullptr);
}

// ---- the pages ----
// ---- the look of the solar pages: cards with an outline, icon badges and bars, like the phone app ----
lv_obj_t* card(lv_obj_t* parent, int x, int y, int w, int h) {
  lv_obj_t* object = box(parent, x, y, w, h, kPanel, 16);
  lv_obj_set_style_border_width(object, 1, 0);
  lv_obj_set_style_border_color(object, lv_color_hex(kOutline), 0);
  return object;
}

// A round badge with a symbol, tinted with the colour of what it stands for.
lv_obj_t* badge(lv_obj_t* parent, int x, int y, int size, const char* symbol, std::uint32_t colour) {
  lv_obj_t* object = box(parent, x, y, size, size, colour, size / 2);
  lv_obj_set_style_bg_opa(object, LV_OPA_20, 0);
  lv_obj_t* icon = lv_label_create(object);
  lv_obj_set_style_text_font(icon, &lv_font_montserrat_24, 0);
  lv_obj_set_style_text_color(icon, lv_color_hex(colour), 0);
  lv_label_set_text(icon, symbol);
  lv_obj_center(icon);
  return object;
}

lv_obj_t* meter(lv_obj_t* parent, int x, int y, int w, int h, const Reading& percent, std::uint32_t colour) {
  lv_obj_t* bar = lv_bar_create(parent);
  lv_obj_set_pos(bar, x, y);
  lv_obj_set_size(bar, w, h);
  lv_obj_set_style_radius(bar, h / 2, 0);
  lv_obj_set_style_radius(bar, h / 2, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(bar, lv_color_hex(kPanelHigh), 0);
  lv_obj_set_style_bg_color(bar, lv_color_hex(colour), LV_PART_INDICATOR);
  lv_bar_set_range(bar, 0, 100);
  lv_bar_set_value(bar, percent ? static_cast<int>(*percent + 0.5) : 0, LV_ANIM_OFF);
  return bar;
}

// The battery symbol that says how full it is.
const char* battery_symbol(const Reading& soc) {
  if (!soc) return LV_SYMBOL_BATTERY_EMPTY;
  return *soc >= 88 ? LV_SYMBOL_BATTERY_FULL : *soc >= 63 ? LV_SYMBOL_BATTERY_3 : *soc >= 38 ? LV_SYMBOL_BATTERY_2 : *soc >= 13 ? LV_SYMBOL_BATTERY_1 : LV_SYMBOL_BATTERY_EMPTY;
}

std::uint32_t soc_colour(const Reading& soc, const Thresholds& limits) { return !soc ? kSoft : *soc <= limits.soc_low_percent ? kWarn : kOk; }

Level inverter_level(const Inverter& inverter) {
  if (!inverter.stale && inverter.mode == "fault") return Level::kAlarm;
  return inverter.stale || !inverter.warnings.empty() ? Level::kWarn : Level::kOk;
}

// A card of the summary opens its page; a card of one equipment also says which one (its place in the list plus one, times 256), and that page opens scrolled to it.
int g_jump_to = -1;
int g_jump_y = 0;   // where that one starts on its page, noted while the page is drawn

void on_card_page(lv_event_t* event) {
  touched();
  const auto asked = reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event));
  g_page = static_cast<Page>(asked % 256);
  g_jump_to = static_cast<int>(asked / 256) - 1;
  later();
}

// ---- the sections of the settings: a card per group, two cells a row, and the page scrolls when a section does not fit ----
// What each one asks is what it asked before the settings were sorted into sections: the fields and the orders behind the PIN (may_set_up) are drawn only with it, and
// every destructive order waits for its second touch on the same button.
constexpr int kCellW = 488, kRowH = 44, kRowStep = 50, kGroupW = 1008;
lv_obj_t* g_group = nullptr;   // the card of the group being drawn
int g_row = 0;                 // where the next row of that group goes
int g_page_y = 0;              // where the next group of the page goes
Page g_clock_back = Page::kSummary;   // where the clock view goes back to: the summary, or the Screen section that opened it
std::string g_export_note;            // how the last export to the card went
// An export with the passwords: the passphrase is typed twice (1: the first time, 2: again), then the export runs apart. 0: no such export is being typed.
int g_export_step = 0;
std::string g_export_first;           // the first typing, wiped as soon as it is compared
bool g_export_running = false;
int g_export_waited = 0;

void forget_export() {
  std::fill(g_export_first.begin(), g_export_first.end(), '\0');
  g_export_first.clear();
  g_export_step = 0;
}

int cell_x(int column) { return 12 + column * 496; }

// The head of a section: Back to the settings, the name and what it holds. The page scrolls when its groups do not fit.
void section_head(const char* name, const char* what) {
  lv_obj_add_flag(g_content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(g_content, LV_DIR_VER);
  button(g_content, 12, 8, 130, 52, word("back"), kPanelHigh, on_nav, static_cast<std::intptr_t>(Page::kSettings), Size::kSmall);
  label(g_content, 156, 4, 856, word(name), Size::kNormal, kAccent);
  label(g_content, 156, 36, 856, word(what), Size::kSmall, kSoft);
  g_page_y = 72;
}

void group_open(const std::string& title) {
  g_group = card(g_content, 8, g_page_y, kGroupW, 60);
  label(g_group, 16, 10, 976, title, Size::kNormal, kInk);
  g_row = 48;
}

void group_close() {
  lv_obj_set_height(g_group, g_row + 8);
  g_page_y += g_row + 8 + 12;
}

void group_row() { g_row += kRowStep; }

// A text of the group across its width, wrapped; the next row goes under it.
void group_text(const std::string& text, std::uint32_t colour, const lv_font_t* font = nullptr) {
  lv_obj_t* object = paragraph(g_group, 14, g_row, 976, text, Size::kSmall, colour);
  lv_obj_set_style_text_align(object, LV_TEXT_ALIGN_LEFT, 0);
  if (font != nullptr) lv_obj_set_style_text_font(object, font, 0);
  lv_obj_update_layout(object);
  g_row += static_cast<int>(lv_obj_get_height(object)) + 8;
}

// What a field shows: on or off, "set" for a secret, or its value.
std::string shown_value(int index) {
  std::string shown = g_actions.value(kSetupFields[index].key);
  if (kSetupFields[index].toggle) return word(shown == "on" ? "value_on" : "value_off");
  if (kSetupFields[index].secret && !shown.empty()) return word("value_set");
  if (shown.empty()) return std::string_view(kSetupFields[index].key) == "web.sources" ? word("web_private") : std::string("-");
  return shown;
}

// A field in a cell of the group (column 0 or 1, or the whole width): its list, or its name and value with a touch that switches it or opens the keyboard.
void field_cell(int column, const char* key, bool wide = false, const std::string& prefix = std::string()) {
  const int index = field_of(key);
  const int x = cell_x(column), w = wide ? 984 : kCellW, at = wide ? 450 : 260;
  const std::string name = prefix + word(kSetupFields[index].name);
  if (has_list(index)) {
    choice_row(g_group, x, g_row, w, kRowH, at, name, index);
    return;
  }
  lv_obj_t* cell = button(g_group, x, g_row, w, kRowH, "", kBack, on_field, index);
  const int y = (kRowH - lv_font_get_line_height(font_of(Size::kSmall))) / 2;
  label(cell, 12, y, at - 18, name, Size::kSmall, kSoft);
  label(cell, at, y, w - at - 12, shown_value(index), Size::kSmall);
}

// An order of a section in a cell of the group.
void group_button(int column, const std::string& text, std::uint32_t colour, lv_event_cb_t callback, std::intptr_t data, std::uint32_t ink = kInk, bool wide = false) {
  button(g_group, cell_x(column), g_row, wide ? 984 : kCellW, kRowH, text, colour, callback, data, Size::kSmall, ink);
}

// A switch that is not a field of the console: its name and on or off, in a cell.
void switch_cell(int column, const std::string& name, bool on, lv_event_cb_t callback) {
  lv_obj_t* cell = button(g_group, cell_x(column), g_row, kCellW, kRowH, "", kBack, callback, 0);
  const int y = (kRowH - lv_font_get_line_height(font_of(Size::kSmall))) / 2;
  label(cell, 12, y, 330, name, Size::kSmall, kSoft);
  label(cell, 350, y, 126, word(on ? "value_on" : "value_off"), Size::kSmall, on ? kWarn : kInk, LV_TEXT_ALIGN_RIGHT);
}

// The card of a section whose settings are closed: the way to open them with the PIN, or that only the console can set them up.
void locked_card() {
  group_open(word("block_no_pin"));
  if (g_state.pin_set) {
    label(g_group, 14, g_row + 10, 470, word("sec_locked"), Size::kSmall, kSoft);
    group_button(1, word("pin_title"), kAccent, on_unlock, 0, kBack);
    group_row();
  } else if (offer_pin()) {   // a server set up and no PIN: the first PIN is made here
    group_text(word("new_pin_hint"), kWarn);
    group_button(0, word("new_pin_title"), kAccent, on_unlock, 0, kBack);
    group_row();
  } else {
    label(g_group, 14, g_row + 10, 970, word("setup_locked"), Size::kSmall, kWarn);
    group_row();
  }
  group_close();
}

// The way out of the page: room under the last group, so that it can be scrolled clear of the navigation bar.
void section_end() { box(g_content, 12, g_page_y + 4, 1, 1, kBack, 0); }

// The two firmware slots, the update of the screen and the radio chip: every order waits for its second touch, and opening a section forgets a first one.
int g_slot_armed = 0;          // 1: a start from the other slot waits for its second touch; 2: a copy does
std::string g_slot_said;       // why the last order was not taken
int g_maintenance_armed = 0;   // 1: erasing the crash report waits for its second touch; 2: the factory reset does; 3: the update of the radio chip does
std::string g_radio_said;      // why the last update of the radio chip was not started
bool g_radio_warned = false;   // the warning of another major version is shown once after the start

void forget_armed() {
  g_update_armed = false;
  g_server_armed = false;
  g_card_armed = -1;
  g_slot_armed = 0;
  g_slot_said.clear();
  g_maintenance_armed = 0;
}

// A card of the settings, or Back from a page that a section opened: the section, with no order left half armed.
void on_section(lv_event_t* event) {
  touched();
  forget_armed();
  g_export_note.clear();
  g_page = static_cast<Page>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  if (g_page == Page::kSettings) ask_pin_at_settings();
  else if (offer_pin()) ask_pin_for(g_page);
  later();
}

// ---- 1. Network: Wi-Fi, the fixed address, the ARMOR server and the web access (all behind the PIN) ----
void page_network() {
  section_head("sec_network", "sec_network_desc");
  if (!may_set_up()) {
    locked_card();
    section_end();
    return;
  }
  group_open("Wi-Fi");
  field_cell(0, "wifi");
  if (g_actions.wifi_scan) group_button(1, word("search_networks"), kPanelHigh, on_field, kSearchCell, kAccent);
  group_row();
  field_cell(0, "wifi.ssid");
  field_cell(1, "wifi.password");
  group_row();
  group_close();

  group_open(word("grp_wifi2"));
  field_cell(0, "wifi2.ssid");
  field_cell(1, "wifi2.password");
  group_row();
  if (g_actions.wifi_scan) {
    group_button(1, word("search_networks"), kPanelHigh, on_field, kSearchBackupCell, kAccent);
    group_row();
  }
  if (!g_state.wifi_using.empty()) group_text(word(g_state.wifi_using == "backup" ? "wifi_on_backup" : "wifi_on_main"), g_state.wifi_using == "backup" ? kWarn : kSoft);
  group_text(word("backup_help"), kSoft);
  group_close();

  // the address of the cable on the left and of the radio on the right: automatic, or the address, mask, gateway and DNS by hand (a fixed address that is not good as a whole is not used)
  group_open(word("grp_ip"));
  label(g_group, cell_x(0) + 4, g_row, 480, "Ethernet", Size::kSmall, kAccent);
  label(g_group, cell_x(1) + 4, g_row, 480, "Wi-Fi", Size::kSmall, kAccent);
  g_row += 30;
  static const char* const kAddress[] = {"dhcp", "ip", "mask", "gw", "dns"};
  for (const char* part : kAddress) {
    const std::string eth = std::string("eth.") + part, radio = std::string("wifi.") + part;
    field_cell(0, eth.c_str());
    field_cell(1, radio.c_str());
    group_row();
  }
  field_cell(0, "rescue");
  group_row();
  group_text(word("rescue_help"), kSoft);
  group_close();

  group_open(word("grp_server"));
  field_cell(0, "server.host");
  field_cell(1, "server.port");
  group_row();
  field_cell(0, "server.tls");
  field_cell(1, "link");
  group_row();
  field_cell(0, "server.user");
  field_cell(1, "server.password");
  group_row();
  field_cell(0, "server.fingerprint", true);
  group_row();
  group_text(word("restart_hint"), kSoft);
  group_close();

  group_open(word("grp_public"));
  field_cell(0, "server.public");
  group_row();
  field_cell(0, "server.public.host");
  field_cell(1, "server.public.port");
  group_row();
  field_cell(0, "server.public.password");
  group_row();
  field_cell(0, "server.public.fingerprint", true);
  group_row();
  group_text(word("public_help"), kSoft);
  group_close();

  // the web access: its switch, who may use it, the address to type in a browser and the fingerprint to compare with what the browser shows
  group_open(word("web_button"));
  field_cell(0, "web");
  field_cell(1, "web.edit");
  group_row();
  field_cell(0, "web.user");
  field_cell(1, "web.password");
  group_row();
  field_cell(0, "web.sources", true);
  group_row();
  field_cell(0, "web.push");   // ARMOR Studio may push a signed firmware image (core/push_gate.hpp): its own switch, off by default
  group_row();
  group_text(word("web_push_help"), kSoft);
  if (g_state.web_running) {
    std::string where;
    if (!g_state.address.empty()) {
      if (web::https_up(g_state.web_state)) where = "https://" + g_state.address;
      if (web::http_up(g_state.web_state, g_state.web_http)) where += (where.empty() ? "http://" : "   http://") + g_state.address;
    }
    label(g_group, 14, g_row, 976, where.empty() ? word("no_address") : where, Size::kNormal, kAccent);
    g_row += 34;
  }
  const char* why = web::state_word(g_state.web_state);
  if (why[0] != '\0') group_text(word(why), g_state.web_on ? kWarn : kSoft);
  if (!g_state.web_fingerprint.empty()) {
    label(g_group, 14, g_row, 976, word("web_fingerprint"), Size::kSmall, kSoft);
    g_row += 26;
    for (int half = 0; half < 2; ++half, g_row += 24) label(g_group, 14, g_row, 976, web::fingerprint_line(g_state.web_fingerprint, half), Size::kSmall, kInk);
    g_row += 6;
  }
  const bool no_account = g_actions.value("web.password").empty();
  group_text(word(no_account ? "web_no_user" : "web_hint"), no_account ? kWarn : kSoft);
  group_close();
  section_end();
}

// ---- 2. Screen: language, brightness, animations, switch-off and the clock (behind the PIN); the clock view for everybody ----
void on_clock_view(lv_event_t*) {
  touched();
  g_clock_back = Page::kScreen;
  g_page = Page::kClock;
  later();
}

void page_screen() {
  section_head("sec_screen", "sec_screen_desc");
  if (!may_set_up()) {
    locked_card();
  } else {
    group_open(word("sec_screen"));
    field_cell(0, "language");
    field_cell(1, "screen.brightness");
    group_row();
    field_cell(0, "screen.animations");
    field_cell(1, "screen.off");
    group_row();
    group_close();
  }
  group_open(word("grp_clock"));
  if (may_set_up()) {
    field_cell(0, "time.zone");
    field_cell(1, "time.ntp");
    group_row();
  }
  group_button(0, word("clock_view"), kPanelHigh, on_clock_view, 0, kAccent);
  group_row();
  group_close();
  g_mic_bar = nullptr;
  g_mic_text = nullptr;
  if (may_set_up() && g_actions.sound) {
    group_open(word("grp_sound"));
    field_cell(0, "sound");
    field_cell(1, "sound.voice");
    group_row();
    field_cell(0, "sound.volume");
    group_button(1, word("sound_test"), kPanelHigh, on_sound_test, 0, kAccent);
    group_row();
    group_text(word("sound_help"), kSoft);
    group_close();
  }
  if (may_set_up()) {   // voice, the extra views and silencing: each off until a person turns it on
    group_open(word("grp_options"));
    field_cell(0, "voice.orders");
    field_cell(1, "sound.repeat");
    group_row();
    group_text(word("voice_orders_help"), kSoft);
    field_cell(0, "view.bank");
    field_cell(1, "view.topology");
    group_row();
    field_cell(0, "alerts.silence");
    group_row();
    group_text(word("silence_help"), kSoft);
    group_close();
  }
  if (may_set_up() && g_actions.microphone) {   // only a level meter, only while this section is shown and asked for
    group_open(word("grp_mic"));
    group_button(0, word(g_mic_test ? "mic_stop" : "mic_test"), kPanelHigh, on_mic_test, 0, kAccent);
    if (g_mic_test) {
      g_mic_bar = meter(g_group, cell_x(1), g_row + 12, 400, 20, Reading(0.0), kOk);
      g_mic_text = label(g_group, cell_x(1) + 410, g_row + 10, 70, "--", Size::kSmall, kInk);
    }
    group_row();
    group_text(word("mic_help"), kSoft);
    group_close();
  }
  section_end();
}

// ---- 3. Equipment: the switch of the orders to a battery and the demonstration (behind the PIN), and the two checkers ----
void page_equipment() {
  section_head("sec_equipment", "sec_equipment_desc");
  if (!may_set_up()) {
    locked_card();
  } else {
    if (g_actions.orders_switch) {   // turned on only with the PIN session open (on_orders_switch), never from the console nor from a browser
      group_open(word("orders_switch"));
      switch_cell(0, word("orders_switch"), g_state.orders_on, on_orders_switch);
      if (g_actions.order_history) group_button(1, word("oh_button"), kPanelHigh, on_orders_history, 0, kAccent);
      group_row();
      group_text(word("orders_help"), kSoft);
      group_close();
    }
    if (g_actions.service_settings) {   // the battery service mode: its own switch, off by default; the sessions it opens are never an order to a battery
      group_open(word("sv_switch"));
      switch_cell(0, word("sv_switch"), g_actions.value("service") == "on", on_service_switch);
      group_button(1, word("sv_open"), kPanelHigh, on_service_open, 0, kAccent);
      group_row();
      group_text(word("sv_switch_help"), kSoft);
      group_row();
      switch_cell(0, word("sv_admin_switch"), g_actions.value("service.admin") == "on", on_service_admin);
      group_row();
      group_text(word("sv_admin_help"), kSoft);
      group_close();
    }
    group_open(word("demo_switch"));   // like the server and the network, it takes effect at the restart
    switch_cell(0, word("demo_switch"), g_actions.value("demo") == "on", on_demo);
    group_row();
    group_text(word("restart_hint"), kSoft);
    group_close();
  }
  if (g_actions.tester) {
    group_open(word("tester_entry"));
    group_button(0, word("tester_entry_battery"), kPanelHigh, on_tester, 0);
    group_button(1, word("tester_entry_inverter"), kPanelHigh, on_tester, 1);
    if (may_set_up()) {   // behind the PIN, like every setting
      group_row();
      field_cell(0, "can.ack", true);
      group_row();
      group_text(word("canx_help"), kSoft);
    }
    group_row();
    group_close();
  }
  section_end();
}

// ---- 4. microSD: its state and space, on or off (behind the PIN), the export of the settings and log, and the firmware of the equipment ----
void on_open_firmware(lv_event_t*);   // the page of the equipment firmware, below
void on_open_import(lv_event_t*);     // the page that takes back an export of the settings, below

std::string card_line() {
  std::string line = word(g_state.sd_state == 2 ? "sd_ready" : g_state.sd_state == 1 ? "sd_none" : "value_off");
  if (g_state.sd_state == 2 && g_state.sd_total > 0)
    line += " - " + word("sd_free") + " " + format_number(static_cast<double>(g_state.sd_free) / 1073741824.0, 2) + " / " + format_number(static_cast<double>(g_state.sd_total) / 1073741824.0, 2) + " GB";
  return line;
}

void on_section_export(lv_event_t*) {
  touched();
  std::string folder;
  const std::string error = g_actions.card_export ? g_actions.card_export(folder) : std::string("no_card");
  g_export_note = error.empty() ? word("sdx_done") + " " + folder : word("sdx_failed") + " (" + error + ")";
  later();
}

// The export with passwords runs in another task (a passphrase takes many rounds): ask every 200 ms whether it has finished; give up after two minutes.
void poll_export(lv_timer_t* timer) {
  std::string folder, error;
  const bool done = g_actions.export_take && g_actions.export_take(folder, error);
  if (!done && ++g_export_waited < 600) return;
  g_export_note = !done ? word("sdx_failed") + " (no_answer)" : error.empty() ? word("sdx_done_secret") + " " + folder : word("sdx_failed") + " (" + error + ")";
  g_export_running = false;
  lv_timer_delete(timer);
  g_drawn_signature.clear();
  later();
}

void on_export_secret(lv_event_t*) {
  touched();
  if (!may_set_up() || g_export_running || !g_actions.export_begin || g_actions.value("sd.passwords") != "on") return;
  forget_export();
  g_export_note.clear();
  g_export_step = 1;
  g_overlay = Overlay::kPassphrase;
  later();
}

// Each typing of the passphrase of an export: the second has to say the same as the first; a mistyped one would make passwords nobody can open.
void export_typed(std::string& typed) {
  if (typed.empty()) {
    forget_export();
  } else if (g_export_step == 1) {
    if (!backup::passphrase_usable(typed)) {
      g_export_note = word("sdx_short");
      forget_export();
    } else {
      g_export_first = typed;
      g_export_step = 2;
      g_overlay = Overlay::kPassphrase;
    }
  } else {
    if (typed != g_export_first) {
      g_export_note = word("sdx_mismatch");
    } else if (may_set_up() && g_actions.export_begin(typed)) {
      g_export_note = word("sdx_working");
      g_export_running = true;
      g_export_waited = 0;
      lv_timer_create(poll_export, 200, nullptr);
    } else {
      g_export_note = word("sdx_failed") + " (busy)";
    }
    forget_export();
  }
}

// ---- the files of the microSD card, to delete them (behind the PIN): a file or a folder with everything inside, after a second touch ----
std::string g_files_folder;                                 // "" the card itself
std::vector<std::pair<std::string, bool>> g_files_entries;  // name, is a folder
std::string g_files_error;
bool g_files_more = false;
int g_files_armed = -1;      // the entry whose delete was touched once
std::string g_files_note;    // how the last delete goes

void read_files() {
  g_files_armed = -1;
  g_files_error = g_actions.card_entries ? g_actions.card_entries(g_files_folder, g_files_entries, g_files_more) : std::string("not_available");
  if (!g_files_error.empty()) g_files_entries.clear();
}
void on_open_files(lv_event_t*) {
  touched();
  if (!may_set_up()) return;
  g_files_folder.clear();
  g_files_note.clear();
  read_files();
  g_page = Page::kFiles;
  later();
}
void on_files_back(lv_event_t*) {   // to the folder above, and from the card itself to the microSD section
  touched();
  g_files_note.clear();
  if (g_files_folder.empty()) {
    g_page = Page::kCard;
  } else {
    g_files_folder = fw::parent(g_files_folder);
    read_files();
  }
  later();
}
void on_files_folder(lv_event_t* event) {
  touched();
  const auto at = static_cast<std::size_t>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  if (at < g_files_entries.size() && g_files_entries[at].second) {
    g_files_folder += "/" + g_files_entries[at].first;
    g_files_note.clear();
    read_files();
    lv_obj_scroll_to_y(g_content, 0, LV_ANIM_OFF);
  }
  later();
}
void poll_remove(lv_timer_t* timer) {
  const std::string result = g_actions.card_remove_result();
  if (result == "removing") return;
  lv_timer_delete(timer);
  g_files_note = result == "done" ? word("cf_done") : word("cf_failed") + " " + result;
  if (g_page == Page::kFiles) read_files();
  later();
}
void on_files_delete(lv_event_t* event) {
  touched();
  const int at = static_cast<int>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  if (!may_set_up() || at < 0 || at >= static_cast<int>(g_files_entries.size())) return;
  if (g_files_armed != at) {
    g_files_armed = at;
    g_files_note.clear();
  } else {
    g_files_armed = -1;
    const std::string error = g_actions.card_remove(g_files_folder + "/" + g_files_entries[static_cast<std::size_t>(at)].first);
    if (error.empty()) {
      g_files_note = word("cf_working");
      lv_timer_create(poll_remove, 200, nullptr);
    } else {
      g_files_note = word("cf_failed") + " " + error;
    }
  }
  later();
}
void page_files() {
  lv_obj_add_flag(g_content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(g_content, LV_DIR_VER);
  button(g_content, 12, 8, 130, 52, word("back"), kPanelHigh, on_files_back, 0);
  label(g_content, 156, 8, 856, word("cf_button"), Size::kNormal);
  label(g_content, 156, 40, 856, g_files_folder.empty() ? std::string("/") : g_files_folder, Size::kSmall, kSoft);
  if (!may_set_up()) {
    locked_card();
    return;
  }
  int row = 76;
  label(g_content, 12, row, 1000, g_files_note.empty() ? word("cf_folder_warn") : g_files_note, Size::kSmall, g_files_note.empty() ? kWarn : kAccent);
  row += 34;
  if (!g_files_error.empty()) {
    label(g_content, 12, row, 1000, g_files_error == "no_card" ? word("fwp_card_none") : g_files_error == "busy" ? word("sd_busy") : word("cf_failed") + " " + g_files_error, Size::kNormal, kSoft);
    return;
  }
  if (g_files_entries.empty()) label(g_content, 12, row, 1000, word("cf_empty"), Size::kNormal, kSoft);
  for (std::size_t i = 0; i < g_files_entries.size(); ++i, row += 58) {
    const auto& [name, folder] = g_files_entries[i];
    const auto at = static_cast<std::intptr_t>(i);
    if (folder)
      button(g_content, 12, row, 780, 52, "[" + name + "]", kPanelHigh, on_files_folder, at, Size::kSmall);
    else
      label(g_content, 24, row + 16, 764, name, Size::kSmall);
    const bool armed = g_files_armed == static_cast<int>(i);
    button(g_content, 808, row, 204, 52, word(armed ? "cf_again" : "cf_delete"), armed ? kAlarm : kPanel, on_files_delete, at, Size::kSmall);
  }
  if (g_files_more) label(g_content, 12, row + 4, 1000, word("cf_more"), Size::kSmall, kSoft);
}

void page_card() {
  section_head("sec_card", "sec_card_desc");
  if (!may_set_up()) locked_card();
  group_open(word("sd_card"));
  label(g_group, 14, g_row, 976, card_line(), Size::kNormal, g_state.sd_state == 1 ? kWarn : kInk);
  g_row += 36;
  if (may_set_up()) {   // it takes effect at once
    switch_cell(0, word("sd_card"), g_actions.value("sdcard") == "on", on_sd);
    group_row();
  }
  group_text(word("sd_shared"), kSoft);
  group_close();
  if (g_actions.card_entries && g_actions.card_remove && g_actions.card_remove_result && g_state.sd_state != 0 && may_set_up()) {
    group_open(word("cf_button"));
    group_button(0, word("cf_button"), kPanelHigh, on_open_files, 0, kAccent);
    group_row();
    group_close();
  }
  // the settings and the log to a folder of the card (no PIN, as before), and an export taken back (with the PIN session)
  const bool may_import = g_actions.import_list && may_set_up();
  if (g_state.sd_state == 2 && (g_actions.card_export || may_import)) {
    group_open(word("grp_backup"));
    if (g_actions.card_export) group_button(0, word("sdx_button"), kPanelHigh, on_section_export, 0);
    if (may_import) group_button(1, word("sdr_button"), kPanelHigh, on_open_import, 0, kAccent);
    group_row();
    if (may_set_up() && g_actions.export_begin) {   // the passwords in an export: a switch, off by default, and only then its button
      field_cell(0, "sd.passwords", true);
      group_row();
      if (g_actions.value("sd.passwords") == "on") {
        group_button(0, word("sdx_secret_button"), kPanelHigh, on_export_secret, 0, kWarn, true);
        group_row();
      }
    }
    if (!g_export_note.empty()) group_text(g_export_note, kAccent);
    group_close();
  }
  if (g_actions.fw_list && g_state.sd_state != 0) {   // a file explorer of the card: equipment firmware prepared with nothing sent, and an image of this screen installed
    group_open(word("fwp_button"));
    group_button(0, word("fwp_button"), kPanelHigh, on_open_firmware, 0, kAccent);
    group_row();
    group_text(word("fwp_nothing_sent"), kWarn);
    group_close();
  }
  section_end();
}

// ---- 5. Updates: this screen (look and install), the two firmware slots and the radio chip (all behind the PIN) ----
void on_slot_order(lv_event_t* event) {
  touched();
  const int which = static_cast<int>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  if (!may_set_up()) return;
  if (g_slot_armed != which) {
    g_slot_armed = which;
    g_slot_said.clear();
  } else {
    g_slot_armed = 0;
    g_slot_said = which == 1 ? g_actions.slot_switch() : g_actions.slot_copy();
    if (which == 1 && g_slot_said.empty() && g_actions.restart) g_actions.restart();
  }
  later();
}

const char* slot_state_word(const std::string& state) {
  return state == "valid" ? "slot_valid" : state == "pending" || state == "new" ? "slot_pending" : state == "invalid" || state == "aborted" ? "slot_failed" : "";
}

std::string radio_step_text(const web::Radio& radio) {
  const std::string& step = radio.update;
  if (step == "reading") return word("radio_step_reading");
  if (step == "checking") return word("radio_step_checking");
  if (step == "ending" || step == "activating") return word("radio_step_ending");
  if (step == "done") return word("radio_step_done");
  if (step == "asking" || step == "begin" || step == "writing")
    return word("radio_step_sending") + " " + std::to_string(radio.total > 0 ? radio.sent * 100 / radio.total : 0) + " %";
  return "";
}

// One line of a radio in its group: its firmware, the library of the screen and what that means.
void radio_line(const web::Radio& radio, bool made_up) {
  if (radio.state == "none") return;
  label(g_group, 14, g_row, 220, (made_up ? std::string("DEMO ") : std::string()) + word("figure_radio"), Size::kSmall, made_up ? kAlarm : kSoft);
  const bool bad = radio.state == "major" || radio.state == "minor";
  label(g_group, 240, g_row, 750, (radio.coprocessor.empty() ? std::string("--") : radio.coprocessor) + " / " + radio.host + "   " + word("radio_state_" + radio.state), Size::kSmall,
        radio.state == "major" ? kAlarm : bad ? kWarn : kInk);
  g_row += 30;
}

void on_maintenance_order(lv_event_t* event);   // below

// The order of maintenance number 3 (on_maintenance_order).
void radio_order() { g_radio_said = g_actions.radio_update ? g_actions.radio_update() : std::string("not_available"); }

void on_radio_look(lv_event_t*) {   // the card is read by a task of its own, never by the drawing one
  touched();
  if (g_actions.radio_look) g_actions.radio_look();
  later();
}

void on_radio_open(lv_event_t*) {   // from the warning of another major version: the section where the radio chip is updated, through the PIN when its settings are closed
  touched();
  g_overlay = Overlay::kNone;
  g_notice = "";
  forget_armed();
  g_page = Page::kUpdates;
  g_scroll_to_radio = true;
  if (!may_set_up() && (g_state.pin_set || offer_pin())) ask_pin_for(Page::kUpdates);
  later();
}

void on_maintenance_order(lv_event_t* event) {
  touched();
  const int which = static_cast<int>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  if (!may_set_up()) return;
  if (g_maintenance_armed != which) {
    g_maintenance_armed = which;
  } else {
    g_maintenance_armed = 0;
    if (which == 1 && g_actions.dump_erase) g_actions.dump_erase();
    if (which == 2 && g_actions.factory_reset && g_actions.factory_reset() && g_actions.restart) g_actions.restart();
    if (which == 3) radio_order();
  }
  later();
}

void page_updates() {
  section_head("sec_updates", "sec_updates_desc");
  if (!may_set_up()) {
    locked_card();
    section_end();
    return;
  }
  // this screen: what GitHub says is out and the button that installs it (never by itself), the daily look and when GitHub was last asked
  group_open(word("grp_this_screen"));
  field_cell(0, "update.check");
  const std::string& state = g_state.update_state;
  const bool busy = state == "installing" || state == "restarting";
  if (!busy && !g_state.update_available.empty() && g_actions.update_install)
    group_button(1, word(g_update_armed ? "update_confirm" : "update_install"), g_update_armed ? kWarn : kPanelHigh, on_update, 0);
  else if (!busy && g_state.update_available.empty() && g_actions.update_check_now)
    group_button(1, word(g_state.update_checking ? "update_checking" : "update_check_now"), kPanelHigh, on_update_check, 0);
  group_row();
  if (busy) {
    group_text(word(state == "installing" ? "update_installing" : "update_restarting"), kAccent);
  } else {
    if (!g_state.update_available.empty() && g_actions.update_install) group_text(word("update_available") + " " + g_state.update_available + " (" + g_state.version + ")", kAccent);
    if (!g_state.update_available.empty() && g_actions.update_install) group_text(word("update_restart_note"), kSoft);
    if (state.rfind("failed:", 0) == 0) group_text(word("update_failed") + " " + reason_word(state.substr(7)), kWarn);
    group_text(word("about_version") + " " + (g_state.version.empty() ? std::string("--") : g_state.version) + "   " + word("update_latest") + " " + (g_state.update_latest.empty() ? std::string("--") : g_state.update_latest), kInk);
    const std::string language(text::effective_language(g_state.language));
    group_text(text::look_sentence(g_state.update_look_age_s, g_state.update_look_reason, language), g_state.update_look_reason.empty() ? kSoft : kWarn);
  }
  group_close();

  // the firmware the ARMOR server holds for this screen: looked for and installed only by a touch, with the same checks as any update
  if (g_actions.server_fw_look) {
    group_open(word("grp_server_fw"));
    const std::string& server = g_state.server_fw_state;
    group_button(0, word("server_fw_look"), kPanelHigh, on_server_fw, 0, kAccent);
    if (server == "found" && !busy && g_actions.server_fw_install) group_button(1, word(g_server_armed ? "update_confirm" : "update_install"), g_server_armed ? kWarn : kPanelHigh, on_server_fw, 1);
    group_row();
    if (server == "looking") group_text(word("server_fw_looking"), kAccent);
    else if (server == "none") group_text(word("server_fw_none"), kSoft);
    else if (server == "found") group_text(word("server_fw_found") + " " + g_state.server_fw_version, kAccent);
    else if (server.rfind("failed:", 0) == 0) group_text(word("update_failed") + " " + reason_word(server.substr(7)), kWarn);
    group_text(word("server_fw_help"), kSoft);
    group_close();
  }

  // the images of the screen kept on the microSD card
  if (g_actions.card_images && g_actions.card_install) {
    group_open(word("grp_card_fw"));
    group_button(0, word("rc_look"), kPanelHigh, on_card_images, 0, kAccent);
    group_row();
    for (std::size_t i = 0; i < g_card_images.size(); ++i) {
      const bool armed = g_card_armed == static_cast<int>(i);
      group_button(0, (armed ? word("update_confirm") + ": " : std::string()) + g_card_images[i], armed ? kWarn : kPanelHigh, on_card_image, static_cast<std::intptr_t>(i), kInk, true);
      group_row();
    }
    const std::string result = g_actions.card_install_result ? g_actions.card_install_result() : std::string();
    if (!g_card_said.empty()) group_text(reason_word(g_card_said), kWarn);
    else if (!result.empty() && result != "installing" && result != "done") group_text(word("update_failed") + " " + reason_word(result), kWarn);
    else if (g_card_looked && g_card_images.empty()) group_text(word("card_fw_none"), kSoft);
    group_text(word("card_fw_help"), kSoft);
    group_close();
  }

  // the two application slots: the version and state of each, start the other one (proved first) or copy the running one into it
  if (g_actions.slots && g_actions.slot_switch && g_actions.slot_copy) {
    group_open(word("slots_button"));
    const std::vector<web::Slot> slots = g_actions.slots();
    for (std::size_t i = 0; i < slots.size() && i < 2; ++i) {
      const web::Slot& slot = slots[i];
      lv_obj_t* object = box(g_group, cell_x(static_cast<int>(i)), g_row, kCellW, 112, kBack);
      label(object, 14, 10, 200, slot.name, Size::kNormal, kAccent);
      label(object, 220, 10, 254, slot.version.empty() ? word("slot_empty_image") : "v" + slot.version, Size::kNormal, kInk, LV_TEXT_ALIGN_RIGHT);
      if (slot.running) label(object, 14, 48, 460, word("slot_running_now"), Size::kSmall, kOk);
      else if (slot.next_boot) label(object, 14, 48, 460, word("slot_starts_next"), Size::kSmall, kWarn);
      const char* slot_state = slot_state_word(slot.state);
      if (*slot_state != '\0') label(object, 14, 78, 460, word(slot_state), Size::kSmall, std::string_view(slot_state) == "slot_failed" ? kWarn : kSoft);
    }
    g_row += 122;
    group_button(0, word(g_slot_armed == 1 ? "slot_confirm" : "slot_boot_other"), g_slot_armed == 1 ? kWarn : kPanelHigh, on_slot_order, 1);
    group_button(1, word(g_slot_armed == 2 ? "slot_confirm" : "slot_copy_button"), g_slot_armed == 2 ? kWarn : kPanelHigh, on_slot_order, 2);
    group_row();
    const std::string copy = g_actions.slot_copy_result ? g_actions.slot_copy_result() : std::string();
    std::string said = g_slot_said.empty() ? std::string() : reason_word(g_slot_said);
    if (said.empty() && !copy.empty()) said = copy == "copying" ? word("slot_copying") : copy == "done" ? word("slot_copied") : reason_word(copy);
    if (!said.empty()) group_text(said, copy == "done" && g_slot_said.empty() ? kOk : kWarn);
    group_text(word("slot_help"), kSoft);
    group_close();
  }

  // the radio chip (ESP32-C6): its firmware against the library of the screen, and its update from the signed image on the microSD card, asked by a person and confirmed with a second touch
  int radio_y = -1;
  if (g_state.radio.state != "none" || g_state.demo_radio) {
    radio_y = g_page_y;
    group_open(word("grp_radio"));
    radio_line(g_state.radio, false);
    if (g_state.demo_radio) radio_line(*g_state.demo_radio, true);
    const std::string& step = g_state.radio.update;
    const bool running = step != "idle" && step != "failed";
    std::string said = running ? radio_step_text(g_state.radio) : step == "failed" ? reason_word(g_state.radio.reason) : std::string();
    if (!g_radio_said.empty() && !running) said = reason_word(g_radio_said);
    if (g_actions.radio_look && g_state.radio.state != "none" && !g_state.demo_radio && !running) {   // what the card holds: asked again by a person, never by itself
      g_row += 6;
      group_button(1, word("rc_look"), kPanelHigh, on_radio_look, 0, kAccent);
      group_row();
    }
    if (g_state.radio.state != "none" && !g_state.radio.card.empty() && !running) {
      const std::string code = g_state.radio.card;
      group_text(text::fill(word("rc_" + code), g_state.radio.image), code == "ready" ? kOk : kSoft);
    }
    if (g_actions.radio_update && g_state.radio.offer && !running) {
      g_row += 6;
      group_button(0, word(g_maintenance_armed == 3 ? "slot_confirm" : "radio_update_button"), g_maintenance_armed == 3 ? kAlarm : kPanelHigh, on_maintenance_order, 3);
      group_row();
      group_text(text::fill(word("radio_update_help"), g_state.radio.image), kSoft);
    }
    if (!said.empty()) group_text(said, running ? kAccent : kWarn);
    group_close();
  }
  section_end();
  if (g_scroll_to_radio && radio_y >= 0) {   // from the warning of another major version: the page opens at the radio chip
    g_scroll_to_radio = false;
    lv_obj_update_layout(g_content);
    lv_obj_scroll_to_y(g_content, radio_y, LV_ANIM_OFF);
  }
}

// ---- 6. System: the PIN, the board check, the log, the crash report, the restart, the factory reset and About ----
void page_system() {
  section_head("sec_system", "sec_system_desc");
  if (!may_set_up()) locked_card();
  if (may_set_up()) {   // the battery of the screen
    group_open(word("grp_battery_own"));
    field_cell(0, "battery");
    field_cell(1, "battery.capacity");
    group_row();
    field_cell(0, "battery.low");
    field_cell(1, "battery.calibration");
    group_row();
    field_cell(0, "battery.curve", true);
    group_row();
    if (g_actions.value("battery") == "on") {
      const battery::State& own = g_state.board_battery;
      group_text(own.present ? std::to_string(own.percent) + " %   " + format_number(own.mv / 1000.0, 2) + " V" : word("battery_none"), own.low ? kWarn : kInk);
    }
    group_text(word("battery_help"), kSoft);
    group_close();
  }
  // the board check and About need no PIN; the figures of the board do
  group_open(word("diag_button"));
  if (g_actions.diagnostics) group_button(0, word("diag_button"), kPanelHigh, on_diagnostics, 0, kAccent);
  group_button(1, word("about_button"), kPanelHigh, on_about, 0, kAccent);
  group_row();
  if (may_set_up() && g_actions.board_figures) {
    int column = 0;
    for (const auto& figure : g_actions.board_figures()) {
      const int x = cell_x(column);
      label(g_group, x + 4, g_row, 220, word(figure.first), Size::kSmall, kSoft);
      label(g_group, x + 230, g_row, 254, figure.second, Size::kSmall, kInk);
      column = 1 - column;
      if (column == 0) g_row += 30;
    }
    if (column != 0) g_row += 30;
  }
  group_close();
  if (!may_set_up()) {
    section_end();
    return;
  }
  group_open(word("pin_field"));
  field_cell(0, "pin");
  field_cell(1, "pin.unlock");
  group_row();
  field_cell(0, "watchdog", true);
  group_row();
  group_text(word("watchdog_help"), kSoft);
  group_close();

  // the crash report, the restart and the factory reset: each destructive order is touched twice
  group_open(word("maintenance_button"));
  const std::size_t dump = g_actions.dump_size ? g_actions.dump_size() : 0;
  group_text(word(dump > 0 ? "crash_kept" : "crash_none"), dump > 0 ? kWarn : kSoft);
  if (dump > 0 && g_actions.dump_erase) {
    group_button(1, word(g_maintenance_armed == 1 ? "slot_confirm" : "crash_erase"), g_maintenance_armed == 1 ? kWarn : kPanelHigh, on_maintenance_order, 1);
    group_row();
  }
  if (g_actions.restart) {
    group_button(0, word("restart"), kPanelHigh, on_restart, 0);
    group_row();
  }
  if (g_actions.factory_reset) {
    group_button(1, word(g_maintenance_armed == 2 ? "slot_confirm" : "factory_button"), g_maintenance_armed == 2 ? kAlarm : kPanelHigh, on_maintenance_order, 2);
    group_row();
    group_text(word("factory_help"), kSoft);
  }
  group_close();

  if (g_actions.log_tail) {   // the last lines of the log, passwords hidden
    group_open(word("log_button"));
    group_text(g_actions.log_tail(), kSoft, &lv_font_montserrat_14);
    group_close();
  }
  section_end();
}

void on_open_flow(lv_event_t*) {
  touched();
  g_page = Page::kFlow;
  later();
}

// A card of the summary that opens the page of the energy flow.
void opens_flow(lv_obj_t* object) {
  lv_obj_add_flag(object, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(object, on_open_flow, LV_EVENT_CLICKED, nullptr);
  lv_obj_set_style_bg_opa(object, LV_OPA_70, LV_STATE_PRESSED);
}

// The figures of one panel input: volts, amps and watts, "--" for what was not said.
std::string input_text(const Reading& volts, const Reading& amps, const Reading& watts) {
  return format_value(volts, 0, "V") + "  " + format_value(amps, 1, "A") + "  " + format_power(watts);
}

std::string ac_text(const Inverter& inverter, const Reading& volts, const Reading& hertz) {
  return format_value(ac_figure(inverter, volts), 0, "V") + "  " + format_value(ac_figure(inverter, hertz), 1, "Hz");
}

std::string supply_text(const Inverter& inverter) { return word(std::string("sup_") + supply_of(inverter)); }

std::string priority_text(const Inverter& inverter) { return inverter.output_priority.empty() ? std::string("--") : word("opri_" + inverter.output_priority); }

// The colour that tells the mode of an inverter at a glance; bypass stands out.
std::uint32_t mode_colour(const std::string& mode) {
  if (mode == "fault") return kAlarm;
  if (mode == "bypass") return kWarn;
  if (mode == "battery" || mode == "battery_test") return kAccent;
  if (mode == "line" || mode == "charging" || mode == "hybrid") return kOk;
  return kSoft;
}

// What an inverter is doing, seen moving: a fault blinks, a bypass breathes, two dots go round while it feeds the house. Nothing moves for an old reading or a figure that is unknown or
// zero; with the animations off the same marks stand still.
void inverter_activity(lv_obj_t* parent, int x, int y, const Inverter& inverter) {
  const std::string& mode = shown_mode(inverter);
  const bool working = !inverter.stale && mode != "fault" && inverter.out_w && *inverter.out_w > flow::kStillWatts;
  const std::uint32_t tint = inverter.stale ? kWarn : mode_colour(mode);
  if (!inverter.stale && mode == "fault") motion::halo(parent, x + 10, y + 10, 30, kAlarm, 1000);
  else if (says_bypass(inverter)) motion::halo(parent, x + 10, y + 10, 30, kWarn, 1800);
  if (working) {
    motion::balancing(parent, x, y, tint, true);
  } else {
    lv_obj_t* still = box(parent, x + 4, y + 4, 12, 12, tint, 6);
    lv_obj_remove_flag(still, LV_OBJ_FLAG_CLICKABLE);
  }
}

// One inverter of the summary. A reading that is old says so instead of a mode and its figures are dimmed.
template <typename Touch>
void inverter_card(int y, const Inverter& inverter, Touch touch) {
  lv_obj_t* panel = card(g_content, 12, y, 1000, 100);
  touch(panel);
  const std::string& mode = shown_mode(inverter);
  const std::uint32_t tint = inverter.stale ? kWarn : mode_colour(mode);
  const std::uint32_t ink = inverter.stale ? kSoft : kInk;
  inverter_activity(panel, layout::kInverterActivityX, layout::kInverterActivityY, inverter);
  label(panel, 14, 10, 260, inverter.node + " / " + inverter.device, Size::kSmall, kInk);
  const bool filled = !inverter.stale && (mode == "bypass" || mode == "fault");
  lv_obj_t* pill = box(panel, 314, 5, 380, 32, filled ? tint : kPanelHigh, 16);
  lv_obj_remove_flag(pill, LV_OBJ_FLAG_CLICKABLE);
  label(pill, 8, 5, 364, inverter.stale ? word("device_old") : word("x_mode") + ": " + word(mode_key(mode)), Size::kSmall, filled ? kBack : tint, LV_TEXT_ALIGN_CENTER);
  label(panel, 704, 10, 232, supply_text(inverter), Size::kSmall, kSoft, LV_TEXT_ALIGN_RIGHT);
  mark(panel, 944, 10, 44, inverter_level(inverter), false);
  const auto figure = [panel](int x, int w, const std::string& name, const std::string& value, std::uint32_t colour) {
    label(panel, x, 42, w, name, Size::kSmall, kSoft);
    label(panel, x, 66, w, value, Size::kNormal, colour);
  };
  figure(14, 360, word("output"),
         format_value(ac_figure(inverter, inverter.out_v), 0, "V") + "  " + format_current(output_current(inverter)) + "  " + format_value(ac_figure(inverter, inverter.out_hz), 1, "Hz"), ink);
  const auto input = [](const Reading& volts, const Reading& amps) { return format_value(volts, 0, "V") + "  " + format_value(amps, 1, "A"); };
  const std::uint32_t sun = inverter.stale ? kSoft : kSun;
  // a soft light beside each panel input that gives current, quicker the more it gives
  const auto giving = [&](int x, const Reading& amps) {
    const flow::Flow power = flow::of_current(amps, !inverter.stale, flow::kModuleFullAmps);
    if (power.direction == flow::Direction::kForward) motion::halo(panel, x, 52, 18, kSun, power.period_ms);
  };
  giving(660, inverter.pv_a);
  if (two_inputs(inverter)) giving(966, inverter.pv2_a);
  if (two_inputs(inverter)) {
    figure(390, 290, word("pv") + " 1", input(inverter.pv_v, inverter.pv_a), sun);
    figure(696, 290, word("pv") + " 2", input(inverter.pv2_v, inverter.pv2_a), sun);
  } else {
    figure(390, 290, word("pv"), input(inverter.pv_v, inverter.pv_a), sun);
    figure(696, 290, word("solar_power"), format_power(inverter.pv_w), sun);
  }
}

void page_summary() {
  const Totals& totals = g_state.snapshot.totals;
  const flow::Plant plant = flow::plant_of(g_state.snapshot, g_state.link);
  // the sun, the batteries and the consumption, joined by the lines the power goes along
  lv_obj_t* sun = card(g_content, 12, 8, 232, 146);
  opens_flow(sun);
  motion::sun(sun, 16, 16, 48, kSun, flow::moving(plant.panels));
  label(sun, 76, 26, 140, word("solar_power"), Size::kSmall, kSoft);
  label(sun, 16, 84, 200, format_power(totals.pv_w), Size::kLarge, kSun);
  const std::uint32_t soc_tint = soc_colour(totals.soc_percent, g_state.limits);
  lv_obj_t* bank = card(g_content, 296, 8, 432, 146);
  badge(bank, 18, 16, 56, (totals.battery_w && *totals.battery_w > 20) ? LV_SYMBOL_CHARGE : battery_symbol(totals.soc_percent), soc_tint);
  label(bank, 90, 14, 180, word("nav_batteries"), Size::kNormal, kInk);
  label(bank, 90, 46, 190, word(flow_key(totals.battery_w)) + (totals.battery_w ? " " + format_power(totals.battery_w) : std::string()), Size::kSmall, kSoft);
  label(bank, 250, 10, 168, format_percent(totals.soc_percent), Size::kLarge, soc_tint, LV_TEXT_ALIGN_RIGHT);
  motion::bar(bank, 18, 88, 396, 20, totals.soc_percent.value_or(-1), plant.battery, soc_tint);
  label(bank, 18, 114, 396, word("stored_energy") + ": " + format_value(totals.energy_kwh, 2, "kWh"), Size::kSmall, kSoft);
  lv_obj_t* home = card(g_content, 780, 8, 232, 146);
  opens_flow(home);
  badge(home, 16, 16, 48, LV_SYMBOL_HOME, kAccent);
  label(home, 76, 26, 140, word("load_power"), Size::kSmall, kSoft);
  label(home, 16, 84, 196, format_power(totals.load_w), Size::kLarge, kInk);
  if (flow::moving(plant.home)) motion::halo(home, 40, 40, 60, kAccent, plant.home.period_ms);   // the house taking power
  const motion::Spot from_sun[] = {{246, 81}, {294, 81}};
  motion::line(g_content, from_sun, 2, plant.panels, kSun);
  const motion::Spot to_home[] = {{730, 81}, {778, 81}};
  motion::line(g_content, to_home, 2, plant.home, kAccent);

  // the equipment, a touch opens its page: a wide card for each inverter (its mode as it reports it, its output and its panels), then the batteries
  lv_obj_add_flag(g_content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(g_content, LV_DIR_VER);
  const auto touchable = [](lv_obj_t* object, Page page, int which) {
    lv_obj_add_flag(object, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(object, on_card_page, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<std::intptr_t>(page) + 256 * static_cast<std::intptr_t>(which + 1)));
    lv_obj_set_style_bg_opa(object, LV_OPA_70, LV_STATE_PRESSED);
  };
  int y = 162, inverter_at = 0;
  for (const Inverter& inverter : g_state.snapshot.inverters) {
    inverter_card(y, inverter, [&](lv_obj_t* object) { touchable(object, Page::kInverters, inverter_at); });
    ++inverter_at;
    y += 104;
  }
  int index = 0;
  for (const Battery& battery : g_state.snapshot.batteries) {
    const Level level = battery_level(battery, g_state.limits);
    const std::uint32_t tint = battery.stale ? kWarn : colour_of(level);
    lv_obj_t* tile_card = card(g_content, 12 + (index % 3) * 336, y + (index / 3) * 100, 328, 92);
    touchable(tile_card, Page::kBatteries, index);
    lv_obj_t* symbol = badge(tile_card, 14, 18, 52, battery_symbol(battery.soc_percent), tint);
    if (!battery.stale && g_state.link == Link::kOnline)   // fills while charging, empties while discharging
      motion::battery_icon(lv_obj_get_child(symbol, 0), battery.current_a ? flow::of_current(battery.current_a, true, flow::kBankFullAmps) : flow::of(battery.power_w, true));
    label(tile_card, 78, 14, 160, battery.node + " / " + battery.device, Size::kSmall, kInk);
    label(tile_card, 78, 40, 160, battery.stale ? word("device_old") : format_value(battery.voltage_v, 2, "V"), Size::kSmall, kSoft);
    label(tile_card, 216, 14, 100, format_percent(battery.soc_percent), Size::kNormal, tint, LV_TEXT_ALIGN_RIGHT);
    mark(tile_card, 216, 56, 100, level, false);
    ++index;
  }
  y += ((index + 2) / 3) * 100;
  if (g_state.snapshot.skipped > 0) label(g_content, 16, y, 980, word("not_shown"), Size::kSmall, kWarn);
  if (g_state.snapshot.batteries.empty() && g_state.snapshot.inverters.empty())
    paragraph(g_content, 112, 260, 800, word(g_state.link == Link::kNever ? "waiting" : "no_devices"), Size::kNormal, kSoft);
}

// The clock view, to be read from across a room like a watch: the time, the charge of the batteries, what the panels give, what the house takes and the mode of the inverter.
void page_clock() {
  const Totals& totals = g_state.snapshot.totals;
  const flow::Plant plant = flow::plant_of(g_state.snapshot, g_state.link);
  lv_obj_t* face = box(g_content, 286, 8, 452, 452, kPanel, 226);
  const auto line = [face](int y, const std::string& text, Size size, std::uint32_t colour) { label(face, 26, y, 400, text, size, colour, LV_TEXT_ALIGN_CENTER); };
  line(56, g_actions.clock ? g_actions.clock() : std::string("--:--"), Size::kLarge, kInk);
  const std::uint32_t soc_tint = soc_colour(totals.soc_percent, g_state.limits);
  line(130, word("nav_batteries"), Size::kSmall, kSoft);
  line(156, format_percent(totals.soc_percent), Size::kLarge, soc_tint);
  motion::bar(face, 96, 220, 260, 18, totals.soc_percent.value_or(-1), plant.battery, soc_tint);
  // the inverter that says it is in bypass, or else the first one whose reading is not old
  const Inverter* told = nullptr;
  for (const Inverter& inverter : g_state.snapshot.inverters)
    if (!inverter.stale && (told == nullptr || (says_bypass(inverter) && !says_bypass(*told)))) told = &inverter;
  const bool live = g_state.link == Link::kOnline;
  line(266, !live ? word("old_data") : told != nullptr ? word(mode_key(shown_mode(*told))) : std::string("--"), Size::kNormal, !live ? kWarn : told != nullptr ? mode_colour(shown_mode(*told)) : kSoft);
  label(face, 56, 318, 170, word("solar_power"), Size::kSmall, kSoft, LV_TEXT_ALIGN_CENTER);
  label(face, 56, 346, 170, format_power(totals.pv_w), Size::kNormal, kSun, LV_TEXT_ALIGN_CENTER);
  label(face, 226, 318, 170, word("load_power"), Size::kSmall, kSoft, LV_TEXT_ALIGN_CENTER);
  label(face, 226, 346, 170, format_power(totals.load_w), Size::kNormal, kInk, LV_TEXT_ALIGN_CENTER);
  motion::sun(g_content, 110, 180, 110, kSun, flow::moving(plant.panels));
  lv_obj_t* home = badge(g_content, 804, 180, 110, LV_SYMBOL_HOME, kAccent);
  lv_obj_remove_flag(home, LV_OBJ_FLAG_CLICKABLE);
  if (flow::moving(plant.home)) motion::halo(g_content, 859, 235, 140, kAccent, plant.home.period_ms);
  // back where it was opened from: the summary (a touch on the time) or the Screen section
  button(g_content, 842, 398, 170, 60, word("back"), kPanelHigh, on_nav, static_cast<std::intptr_t>(g_clock_back), Size::kSmall);
}

void on_open_clock(lv_event_t*) {
  touched();
  g_clock_back = Page::kSummary;
  g_page = Page::kClock;
  later();
}

// A touch on the coverage icon shows the figures of the Wi-Fi link (the network, the address, the signal, the channel, the cuts and the last answer of the server) on the About page.
void on_open_wifi(lv_event_t*) {
  touched();
  if (g_page != Page::kAbout) g_about_back = g_page;
  g_page = Page::kAbout;
  later();
}

// The energy flow: panels, inverter, batteries, house and grid, each with its W, V, A and Hz as the inverter tells them ("--" for what it does not say). A line moves only for a
// power the server gave and that is not old; the grid line moves only for a power the inverters measure (never an estimate).
void page_flow() {
  const Totals& totals = g_state.snapshot.totals;
  const flow::Plant plant = flow::plant_of(g_state.snapshot, g_state.link);
  const Inverter* told = nullptr;   // the inverter whose volts, amps and hertz are shown: the first one whose reading is not old
  for (const Inverter& inverter : g_state.snapshot.inverters)
    if (!inverter.stale && told == nullptr) told = &inverter;
  const auto node = [](int x, int y, int w, int h, const std::string& name, const std::string& value, std::uint32_t colour) {
    lv_obj_t* object = card(g_content, x, y, w, h);
    label(object, 84, 16, w - 96, name, Size::kSmall, kSoft);
    label(object, 84, 44, w - 96, value, Size::kNormal, colour);
    return object;
  };
  const auto detail = [](lv_obj_t* object, int y, const std::string& text) { label(object, 18, y, 240, text, Size::kSmall, kSoft); };
  lv_obj_t* panels = node(12, 8, 270, 140, word("solar_power"), format_power(totals.pv_w), kSun);
  motion::sun(panels, 18, 22, 52, kSun, flow::moving(plant.panels));
  if (told != nullptr) {
    const Inverter& i = *told;
    const auto input = [](const Reading& v, const Reading& a, const Reading& w) { return format_value(v, 0, "V") + " " + format_value(a, 1, "A") + " " + format_power(w); };
    if (two_inputs(i)) {
      detail(panels, 82, word("pv") + " 1: " + input(i.pv_v, i.pv_a, first_input_w(i)));
      detail(panels, 108, word("pv") + " 2: " + input(i.pv2_v, i.pv2_a, i.pv2_w) + (i.pv3_v ? "  3: " + format_value(i.pv3_v, 0, "V") : std::string()));
    } else {
      detail(panels, 92, format_value(i.pv_v, 0, "V") + "  " + format_value(i.pv_a, 1, "A") + (i.pv_a_calculated ? " (" + word("calculated") + ")" : std::string()));
    }
  }
  lv_obj_t* grid = node(12, 236, 270, 130, word("grid"), plant.grid_volts ? format_value(plant.grid_volts, 0, "V") + (plant.grid_hz ? "  " + format_value(plant.grid_hz, 1, "Hz") : std::string()) : std::string("--"), flow::grid_present(plant) ? kInk : kSoft);
  badge(grid, 18, 22, 52, LV_SYMBOL_POWER, flow::grid_present(plant) ? kAccent : kSoft);
  detail(grid, 82, format_value(told != nullptr ? told->grid_a : Reading{}, 1, "A") + "  " + (plant.grid_w ? format_power(plant.grid_w) : std::string("-- W")));
  // the way the node says the power goes (it knows the idle threshold of its port); without it, a negative figure is feeding the grid
  if (told != nullptr && !told->grid_direction.empty()) detail(grid, 104, word(("gd_" + told->grid_direction).c_str()));
  else if (plant.grid_w && *plant.grid_w < 0) detail(grid, 104, word("grid_feeding"));
  std::string modes, supply;
  bool bypass = false;   // some inverter says it is in bypass: that one is told by the box and the house is joined to the grid
  for (const Inverter& inverter : g_state.snapshot.inverters) bypass = bypass || (plant.live && says_bypass(inverter));
  for (const Inverter& inverter : g_state.snapshot.inverters) {
    if (!inverter.stale && (!bypass || says_bypass(inverter))) {
      modes = word(mode_key(shown_mode(inverter)));
      supply = supply_text(inverter);
      break;
    }
  }
  if (!plant.live) modes = word("old_data");
  lv_obj_t* hub = node(377, 110, 270, 130, word("nav_inverters"), modes.empty() ? std::string("--") : modes, plant.live ? kInk : kWarn);
  badge(hub, 18, 39, 52, LV_SYMBOL_CHARGE, plant.live ? kOk : kWarn);
  if (plant.live && !supply.empty() && !bypass) label(hub, 84, 80, 174, supply, Size::kSmall, kSoft);
  if (bypass) lv_obj_set_style_border_color(hub, lv_color_hex(kWarn), 0), lv_obj_set_style_border_width(hub, 3, 0);
  lv_obj_t* home = node(742, 110, 270, 130, word("load_power"), format_power(totals.load_w), kInk);
  badge(home, 18, 22, 52, LV_SYMBOL_HOME, kAccent);
  if (told != nullptr)
    detail(home, 88, format_value(ac_figure(*told, told->out_v), 0, "V") + "  " + format_current(output_current(*told)) + "  " + format_value(ac_figure(*told, told->out_hz), 1, "Hz"));
  const std::uint32_t soc_tint = soc_colour(totals.soc_percent, g_state.limits);
  lv_obj_t* bank = node(377, 322, 270, 130, word("nav_batteries") + "  " + format_percent(totals.soc_percent),
                        totals.battery_w ? format_power(totals.battery_w) : std::string("--"), soc_tint);
  label(bank, 84, 70, 174, word(flow_key(totals.battery_w)) + (told != nullptr ? "  " + format_value(told->battery_v, 1, "V") + " " + format_value(told->battery_a, 1, "A") : std::string()), Size::kSmall, kSoft);
  badge(bank, 18, 22, 52, battery_symbol(totals.soc_percent), soc_tint);
  motion::bar(bank, 18, 98, 234, 20, totals.soc_percent.value_or(-1), plant.battery, soc_tint);
  const motion::Spot from_sun[] = {{284, 78}, {330, 78}, {330, 150}, {375, 150}};
  motion::line(g_content, from_sun, 4, plant.panels, kSun);
  const motion::Spot from_grid[] = {{284, 300}, {330, 300}, {330, 200}, {375, 200}};
  if (bypass) {
    // straight from the grid to the house, round the inverter
    const motion::Spot around[] = {{284, 300}, {877, 300}, {877, 242}};
    motion::line(g_content, around, 3, plant.home, kWarn);
    label(g_content, 520, 266, 220, word("mode_bypass"), Size::kNormal, kWarn, LV_TEXT_ALIGN_CENTER);
  } else {
    motion::line(g_content, from_grid, 4, plant.grid, kAccent);   // moves only for a power the inverters measure
  }
  const motion::Spot to_home[] = {{649, 174}, {740, 174}};
  motion::line(g_content, to_home, 2, plant.home, kAccent);
  const motion::Spot to_bank[] = {{512, 242}, {512, 320}};
  motion::line(g_content, to_bank, 2, plant.battery, plant.battery.direction == flow::Direction::kBackward ? motion::kDischargeColour : motion::kChargeColour);
  button(g_content, 742, 390, 270, 62, word("back"), kPanelHigh, on_nav, static_cast<std::intptr_t>(Page::kSummary), Size::kSmall);
  if (g_actions.energy_take) button(g_content, 12, 390, 270, 62, word("energy_page"), kPanelHigh, on_open_energy, 0, Size::kSmall);
  if (g_state.view_topology && g_actions.topology_take) button(g_content, 742, 8, 270, 62, word("topology_button"), kPanelHigh, on_open_topology, 0, Size::kSmall);
}

// A small figure inside a card: its name over its value.
void stat(lv_obj_t* parent, int x, int y, int w, const std::string& name, const std::string& value, std::uint32_t colour = kInk) {
  lv_obj_t* cell = box(parent, x, y, w, 62, kPanelHigh, 10);
  label(cell, 10, 6, w - 20, name, Size::kSmall, kSoft);
  label(cell, 10, 30, w - 20, value, Size::kNormal, colour);
}

// Everything the server told of one piece of equipment (core/device_facts.hpp), from `y` down; returns where the next thing goes.
std::string fact_text(const std::string& value) { return !value.empty() && value.front() == '@' ? word(value.substr(1)) : value; }

int draw_facts(int y, const Facts& facts) {
  int column = 0;
  for (const Fact& fact : facts) {
    const std::string name = word(fact.word) + (fact.suffix.empty() ? std::string() : " " + fact_text(fact.suffix));
    if (fact.value.empty()) {   // the title of a section
      if (column != 0) y += 34;
      column = 0;
      label(g_content, 16, y + 8, 980, name, Size::kNormal, kAccent);
      y += 44;
      continue;
    }
    const std::string value = fact_text(fact.value);
    if (value.size() > 22 || name.size() > 30) {   // across the page, wrapped under its name
      if (column != 0) y += 34;
      column = 0;
      label(g_content, 16, y, 400, name, Size::kSmall, kSoft);
      lv_obj_t* long_value = paragraph(g_content, 424, y, 576, value, Size::kSmall, kInk);
      lv_obj_set_style_text_align(long_value, LV_TEXT_ALIGN_LEFT, 0);
      lv_obj_update_layout(long_value);
      y += std::max(34, static_cast<int>(lv_obj_get_height(long_value)) + 8);
      continue;
    }
    const int x = 16 + column * 500;
    label(g_content, x, y, 270, name, Size::kSmall, kSoft);
    label(g_content, x + 276, y, 208, value, Size::kSmall, kInk);
    column = 1 - column;
    if (column == 0) y += 34;
  }
  return column != 0 ? y + 34 : y;
}

void page_batteries() {
  lv_obj_add_flag(g_content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(g_content, LV_DIR_VER);
  int y = 8;
  if (g_actions.camera_start) {   // a battery found by the QR of its label (only when a camera answered at the start)
    button(g_content, 812, 8, 200, 48, word("scan_button"), kAccent, on_scan, 0, Size::kNormal, kBack);
    y = 66;
  }
  if (g_state.view_bank && g_actions.history_ask && g_actions.history_take && !g_state.snapshot.batteries.empty()) {
    button(g_content, y > 8 ? 596 : 812, 8, 200, 48, word("bank_button"), kPanelHigh, on_open_bank, 0, Size::kSmall);
    y = 66;
  }
  if (!g_state.snapshot.batteries.empty()) {   // the sockets the server lists, and how many answer now (as the top of the Batteries menu of Studio)
    label(g_content, 16, 20, 560, word("sockets") + ": " + sockets_text(socket_count(g_state.snapshot.batteries)), Size::kSmall, kSoft);
    y = std::max(y, 66);
  }
  bool any = false;
  for (std::size_t b = 0; b < g_state.snapshot.batteries.size(); ++b) {
    const Battery& battery = g_state.snapshot.batteries[b];
    if (static_cast<int>(b) == g_jump_to) g_jump_y = y - 8;
    any = true;
    const Level level = battery_level(battery, g_state.limits);
    const std::uint32_t tint = battery.stale ? kWarn : colour_of(level);
    // what the whole bank says of its cells and its temperature, from its modules
    double lowest = 0, highest = 0, hottest = -1000;
    bool cells = false, hot = false;
    int present = 0;
    for (const Module& module : battery.stack) {
      if (module.present) ++present;
      if (module.temperature_c && *module.temperature_c > hottest) { hottest = *module.temperature_c; hot = true; }
      const std::optional<CellStats> stats = cell_stats(module.cells_v, module.cells_unread);
      if (!stats) continue;
      if (!cells || stats->min_v < lowest) lowest = stats->min_v;
      if (!cells || stats->max_v > highest) highest = stats->max_v;
      cells = true;
    }
    const int spread = cells ? static_cast<int>((highest - lowest) * 1000.0 + 0.5) : -1;

    lv_obj_t* head = card(g_content, 12, y, 1000, 254);
    // what moves is only what the server said now: no old bank, no silent server
    const bool fresh = g_state.link == Link::kOnline && !battery.stale;
    const flow::Flow bank_flow = battery.current_a ? flow::of_current(battery.current_a, fresh, flow::kBankFullAmps) : flow::of(battery.power_w, fresh);
    lv_obj_t* bank_badge = badge(head, 18, 14, 56, battery_symbol(battery.soc_percent), tint);
    motion::battery_icon(lv_obj_get_child(bank_badge, 0), bank_flow);
    // the places are those of core/screen_layout.hpp, whose test fails when a moving mark is drawn over a word or an icon
    if (fresh) motion::halo(head, layout::kBankHaloX, layout::kBankHaloY, layout::kBankHaloSize, tint, level >= Level::kAlarm ? 1000 : level == Level::kWarn ? 2000 : 3600);
    if (battery.balancing && *battery.balancing >= 0.5) motion::balancing(head, layout::kBankOrbitX, layout::kBankOrbitY, 0xF5B942, fresh);
    const std::string maker = maker_text(stack_maker(battery), word("deduced"));
    label(head, 92, 12, 520, battery.node + " / " + battery.device, Size::kNormal, kInk);
    label(head, 92, 44, layout::kBankMakerW, maker.empty() ? battery.model : (battery.model.empty() ? maker : maker + " - " + battery.model), Size::kSmall, kSoft);
    mark(head, 640, 46, 170, level, true);
    label(head, 820, 8, 164, format_percent(battery.soc_percent), Size::kLarge, tint, LV_TEXT_ALIGN_RIGHT);
    motion::bar(head, 18, 80, 964, 22, battery.soc_percent.value_or(-1), bank_flow, tint);
    // the figures of the bank
    // the cells need room for both voltages
    const int w = 136, wide_t = 156, wide_cells = 214, gap = 10;
    const int x_t = 18 + (w + gap) * 3, x_cells = x_t + wide_t + gap, x_spread = x_cells + wide_cells + gap;
    stat(head, 18, 108, w, word("voltage"), format_value(battery.voltage_v, 2, "V"));
    stat(head, 18 + (w + 10), 108, w, word("current"), format_value(battery.current_a, 2, "A"));
    stat(head, 18 + (w + 10) * 2, 108, w, word("chart_power"), format_power(battery.power_w),
         bank_flow.direction == flow::Direction::kForward ? motion::kChargeColour : bank_flow.direction == flow::Direction::kBackward ? motion::kDischargeColour : kInk);
    stat(head, x_t, 108, wide_t, word("temperature"), hot ? format_value(hottest, 1, "°C") : std::string("--"));
    if (hot) {
      const bool too_hot = hottest >= g_state.limits.temp_high_c, too_cold = hottest <= g_state.limits.temp_low_c;
      motion::thermometer(head, x_t + wide_t - 22, 118, hottest, too_hot ? kAlarm : too_cold ? kAccent : kOk, too_hot || too_cold, fresh);
    }
    stat(head, x_cells, 108, wide_cells, word("cells"), cells ? format_value(lowest, 3, "") + " - " + format_value(highest, 3, "V") : std::string("--"));
    stat(head, x_spread, 108, w, word("spread"), spread >= 0 ? std::to_string(spread) + " mV" : std::string("--"), spread > g_state.limits.spread_warn_mv ? kWarn : kInk);
    // capacity, energy, health and modules
    std::string line;
    if (battery.capacity_ah) {
      line = word("capacity") + ": " + format_value(battery.capacity_ah, 0, "Ah");
      if (battery.full_capacity_ah) line += " / " + format_value(battery.full_capacity_ah, 0, "Ah");
    }
    if (battery.energy_kwh) line += (line.empty() ? "" : "   ") + word("stored_energy") + ": " + format_value(battery.energy_kwh, 2, "kWh");
    if (battery.stack_health_percent) line += (line.empty() ? "" : "   ") + word("stack_health") + ": " + format_percent(battery.stack_health_percent);
    line += (line.empty() ? "" : "   ") + word("modules") + ": " + std::to_string(present > 0 ? present : static_cast<int>(battery.stack.size()));
    label(head, 18, 182, 964, line, Size::kSmall, kSoft);
    // the line under the figures: what is wrong, how long the bank lasts and, when the cells are far apart, which ones are the extremes
    if (battery.stale) {
      label(head, 18, 212, 780, word("device_old"), Size::kSmall, kWarn);
    } else {
      std::string extra;
      if (battery.alarm || battery.protecting) extra = word(battery.alarm ? "battery_alarm" : "bms_protect");
      if (const std::optional<TimeLeft> left = time_left(battery))
        extra += (extra.empty() ? "" : "   ") + text::fill(word(left->to_full ? "time_full" : "time_empty"), hours_text(left->hours));
      if (const std::optional<BankEnds> ends = bank_ends(battery); ends && spread >= g_state.limits.spread_warn_mv) {
        extra += (extra.empty() ? "" : "   ") + text::fill(word("cell_min_at"), std::to_string(ends->lowest.module), std::to_string(ends->lowest.cell + 1));
        extra += "   " + text::fill(word("cell_max_at"), std::to_string(ends->highest.module), std::to_string(ends->highest.cell + 1));
      }
      if (!extra.empty()) label(head, 18, 212, 780, extra, Size::kSmall, battery.alarm ? kAlarm : battery.protecting ? kWarn : kSoft);
    }
    button(head, 812, 206, 170, 40, word("charts"), kPanelHigh, on_open_history, static_cast<std::intptr_t>(b), Size::kSmall);
    y += 264;

    // the modules, a touch opens its cells
    int column = 0;
    for (const Module& module : battery.stack) {
      const Level module_state = battery.stale ? Level::kWarn : module_level(module, g_state.limits);
      const int x = 12 + column * 252;
      lv_obj_t* tile_card = card(g_content, x, y, 244, 112);
      lv_obj_set_style_border_color(tile_card, lv_color_hex(module_state == Level::kOk ? kOutline : colour_of(module_state)), 0);
      lv_obj_set_style_border_width(tile_card, module_state == Level::kOk ? 1 : 3, 0);
      lv_obj_add_flag(tile_card, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_add_event_cb(tile_card, on_module, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<std::intptr_t>(b * 100 + static_cast<std::size_t>(module.n))));
      lv_obj_set_style_bg_opa(tile_card, LV_OPA_70, LV_STATE_PRESSED);
      label(tile_card, 14, 8, 130, word("module") + " " + std::to_string(module.n), Size::kSmall, kSoft);
      label(tile_card, 120, 4, 112, format_percent(module.soc_percent), Size::kNormal, colour_of(module_state), LV_TEXT_ALIGN_RIGHT);
      label(tile_card, 14, 40, 216, format_value(module.voltage_v, 2, "V") + "   " + format_value(module.temperature_c, 1, "°C"), Size::kSmall, kInk);
      const std::optional<CellStats> stats = cell_stats(module.cells_v, module.cells_unread);
      label(tile_card, 14, 68, 178, word("spread") + ": " + (stats ? std::to_string(stats->delta_mv) + " mV" : std::string("--")), Size::kSmall, kSoft);
      const bool live = fresh && module.present && !module.absent;
      if (live && module_state != Level::kOk) motion::halo(tile_card, 208, 82, 30, colour_of(module_state), module_state >= Level::kAlarm ? 1000 : 2000);
      mark(tile_card, 196, 70, 40, module_state, false);
      if (module.balancing_known && !module.cells_balancing.empty()) motion::balancing(tile_card, 206, 70, 0xF5B942, live);
      motion::bar(tile_card, 14, 96, 216, 9, module.soc_percent.value_or(-1), flow::of_current(module.current_a, live, flow::kModuleFullAmps), colour_of(module_state));
      if (++column == 4) {
        column = 0;
        y += 122;
      }
    }
    if (column != 0) y += 122;
    y += 6;
  }
  if (!any) paragraph(g_content, 112, 180, 800, word(g_state.link == Link::kNever ? "waiting" : "no_devices"), Size::kNormal, kSoft);
}

void page_cells() {
  if (g_battery >= g_state.snapshot.batteries.size()) return page_batteries();
  const Battery& battery = g_state.snapshot.batteries[g_battery];
  const Module* module = nullptr;
  for (const Module& candidate : battery.stack)
    if (candidate.n == g_module) module = &candidate;
  if (module == nullptr) return page_batteries();

  const Level level = battery.stale ? Level::kWarn : module_level(*module, g_state.limits);
  button(g_content, 12, 8, 130, 52, word("back"), kPanelHigh, on_back, 0);
  const std::string maker = maker_text(module->maker.name.empty() ? stack_maker(battery) : module->maker, word("deduced"));
  label(g_content, 160, 8, 460, word("module") + " " + std::to_string(module->n) + " - " + battery.node + " / " + battery.device, Size::kNormal);
  const std::string health = battery.stack_health_percent ? word("stack_health") + " " + format_percent(battery.stack_health_percent) : std::string();
  label(g_content, 160, 40, 460, maker.empty() ? health : health.empty() ? maker : maker + " - " + health, Size::kSmall, kSoft);
  mark(g_content, 640, 22, 170, level);
  label(g_content, 820, 22, 192, format_value(module->temperature_c, 1, "°C") + "  " + format_percent(module->soc_percent), Size::kSmall, kInk, LV_TEXT_ALIGN_RIGHT);

  const std::optional<CellStats> stats = cell_stats(module->cells_v, module->cells_unread);
  lv_obj_t* chart = box(g_content, 12, 68, 1000, 292, kPanel);
  if (!stats) {
    paragraph(chart, 100, 130, 800, word("no_cells"), Size::kNormal, kSoft);
  } else {
    const int count = static_cast<int>(module->cells_v.size());
    const int step = 984 / (count < 15 ? 15 : count);
    for (int c = 0; c < count; ++c) {
      const double volts = module->cells_v[static_cast<std::size_t>(c)];
      const bool unread = is_unread(module->cells_unread, static_cast<std::size_t>(c));
      Level own = unread ? Level::kFault : cell_level(volts, g_state.limits);
      if (std::find(module->soh_abnormal.begin(), module->soh_abnormal.end(), c) != module->soh_abnormal.end()) own = worst(own, Level::kWarn);
      for (const BatteryState& state : module->states)
        if (state.cell == c) own = worst(own, state_level(state));
      const int x = 8 + c * step, full = 194, high = unread ? 0 : 6 + static_cast<int>(cell_bar(volts) * (full - 6));
      if (!(module->balancing_known && std::find(module->cells_balancing.begin(), module->cells_balancing.end(), c) != module->cells_balancing.end()))
        label(chart, x, 6, step, std::to_string(c + 1), Size::kSmall, kSoft, LV_TEXT_ALIGN_CENTER);
      box(chart, x + 8, 32, step - 16, full, kPanelHigh, 4);
      // the highest and the lowest cell of the battery are told by the colour of the whole bar (orange and blue); a level of warning or alarm keeps its own colour
      const bool balancing = module->balancing_known && std::find(module->cells_balancing.begin(), module->cells_balancing.end(), c) != module->cells_balancing.end();
      const bool is_top = !unread && stats->delta_mv > 0 && static_cast<std::size_t>(c) == stats->max_index;
      const bool is_bottom = !unread && stats->delta_mv > 0 && static_cast<std::size_t>(c) == stats->min_index;
      const std::uint32_t bar_colour = own >= Level::kAlarm ? kAlarm : own == Level::kWarn ? kWarn : is_top ? 0xF97316 : is_bottom ? 0x60A5FA : kAccent;
      if (high > 0) box(chart, x + 8, 32 + full - high, step - 16, high, bar_colour, 4);
      if (balancing) {   // the cell the BMS is balancing: a dashed look, a ring round the bar and a mark over it
        lv_obj_t* ring = box(chart, x + 5, 29, step - 10, full + 6, kAccent, 6);
        lv_obj_set_style_bg_opa(ring, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(ring, 2, 0);
        lv_obj_set_style_border_color(ring, lv_color_hex(0xF5B942), 0);
        if (g_state.link == Link::kOnline && !battery.stale) motion::halo(chart, x + step / 2, 44, step - 12 > 28 ? 28 : step - 12, 0xF5B942, 1800);
        label(chart, x, 6, step, std::to_string(c + 1) + "*", Size::kSmall, 0xF5B942, LV_TEXT_ALIGN_CENTER);
      }
      if (own == Level::kFault) mark(chart, x + step / 2 - 12, 40, 40, own, false);
      if (own == Level::kAlarm) mark(chart, x + step / 2 - 12, 40, 40, own, false);
      // the highest and the lowest cell are named on their bar (a cell is named once even when all are equal)
      if (!unread && stats->delta_mv > 0 && (static_cast<std::size_t>(c) == stats->max_index || static_cast<std::size_t>(c) == stats->min_index)) {
        const bool top = static_cast<std::size_t>(c) == stats->max_index;
        const std::uint32_t tint = top ? 0xF97316 : 0x60A5FA;
        lv_obj_t* pill = box(chart, x + 4, 200, step - 8, 24, tint, 6);
        label(pill, 0, 2, step - 8, word(top ? "max" : "min"), Size::kSmall, kBack, LV_TEXT_ALIGN_CENTER);
      }
      // three decimals do not fit under sixteen bars, so the figure is written in millivolts when the bars are narrow
      label(chart, x, 232, step, unread ? std::string("--") : step >= 62 ? format_number(volts, 3) : format_number(volts * 1000.0, 0), Size::kSmall, own >= Level::kAlarm ? kAlarm : kInk, LV_TEXT_ALIGN_CENTER);
    }
    label(chart, 16, 254, 968,
          word("min") + " " + format_number(stats->min_v, 3) + " V (" + std::to_string(stats->min_index + 1) + ")     " + word("max") + " " + format_number(stats->max_v, 3) + " V (" +
              std::to_string(stats->max_index + 1) + ")     " + word("spread") + " " + std::to_string(stats->delta_mv) + " mV",
          Size::kSmall, kSoft, LV_TEXT_ALIGN_CENTER);
  }
  // what the BMS of the battery is doing: how many cells it balances (the contract gives the count, not which ones)
  if (module->balancing_known) {   // this module says which cells: their numbers, and "0" when none
    std::string which;
    for (const int cell : module->cells_balancing) which += (which.empty() ? "" : ", ") + std::to_string(cell + 1);
    label(g_content, 16, 346, 990, word("balancing") + ": " + std::to_string(module->cells_balancing.size()) + (which.empty() ? std::string() : "   (" + which + ")"), Size::kSmall, which.empty() ? kSoft : 0xF5B942);
  } else if (battery.balancing) {
    const int balancing = static_cast<int>(*battery.balancing + 0.5);
    label(g_content, 16, 346, 990, word("balancing") + ": " + std::to_string(balancing) + (balancing > 0 ? "   (" + word("balancing_which") + ")" : std::string()), Size::kSmall, balancing > 0 ? kAccent : kSoft);
  } else {
    // many batteries (every Pylontech) do not say it: the line stays, so that its absence is not taken for a fault of the screen
    label(g_content, 16, 346, 990, word("balancing") + ": " + word("balancing_unknown"), Size::kSmall, kSoft);
  }
  lv_obj_add_flag(g_content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(g_content, LV_DIR_VER);
  button(g_content, 12, 374, 240, 70, word("check"), kPanelHigh, on_operation, static_cast<std::intptr_t>(Operation::kCheck));
  button(g_content, 260, 374, 240, 70, word("reset_counters"), kPanelHigh, on_operation, static_cast<std::intptr_t>(Operation::kResetCounters));
  button(g_content, 508, 374, 240, 70, word("details"), kPanelHigh, on_open_detail, 0);
  button(g_content, 756, 374, 256, 70, word("charts"), kPanelHigh, on_open_history_of_module, 0);
  // clearing the stored errors goes through the same switch, PIN and server as resetting the counters, so one line explains both
  button(g_content, 12, 454, 240, 52, word("clear_faults"), kPanelHigh, on_operation, static_cast<std::intptr_t>(Operation::kClearFaults), Size::kSmall);
  // the history of the cells of this battery, one small chart for each (it needs the server's history, so the button is there only when the screen can ask for it)
  if (g_actions.cell_history_ask && g_actions.cell_history_take) button(g_content, 260, 454, 240, 52, word("cell_charts"), kPanelHigh, on_open_cell_charts, 0, Size::kSmall);
  const WriteBlock block = first_block(write_context(Operation::kResetCounters));
  if (block != WriteBlock::kNotConfirmed) paragraph(g_content, 16, 514, 990, word(block_key(block)), Size::kSmall, kSoft);
  // Lock and the camera share the end of the row; each keeps its place whether the other is there or not
  if (g_state.pin_session) button(g_content, 724, 454, 140, 52, word("lock_now"), kPanelHigh, on_lock, 0, Size::kSmall);
  if (g_actions.camera_start) button(g_content, 872, 454, 140, 52, word("scan_button"), kAccent, on_scan, 0, Size::kSmall, kBack);
}

// The chart itself: a line chart of LVGL with the grid of points the model worked out (a gap in the readings is a gap in the line), the levels as flat lines of their own colour and the
// ticks of both axes written beside it. Nothing is drawn that the readings do not say.
void draw_chart(const Plot& plot, const ChartDef& def) {
  lv_obj_t* chart = lv_chart_create(g_content);
  g_chart_object = chart;
  lv_obj_set_pos(chart, kChartX, kChartY);
  lv_obj_set_size(chart, kChartW, kChartH);
  lv_obj_set_style_bg_color(chart, lv_color_hex(kPanel), 0);
  lv_obj_set_style_bg_opa(chart, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(chart, 1, 0);
  lv_obj_set_style_border_color(chart, lv_color_hex(kOutline), 0);
  lv_obj_set_style_radius(chart, 8, 0);
  lv_obj_set_style_pad_all(chart, 0, 0);
  lv_obj_set_style_line_color(chart, lv_color_hex(kOutline), LV_PART_MAIN);
  lv_obj_set_style_line_width(chart, 1, LV_PART_MAIN);
  lv_obj_set_style_line_width(chart, 3, LV_PART_ITEMS);
  lv_obj_set_style_width(chart, 0, LV_PART_INDICATOR);   // a line without a dot at each point
  lv_obj_set_style_height(chart, 0, LV_PART_INDICATOR);
  lv_obj_add_flag(chart, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(chart, on_chart_touch, LV_EVENT_PRESSED, nullptr);
  lv_obj_add_event_cb(chart, on_chart_touch, LV_EVENT_PRESSING, nullptr);
  lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
  lv_chart_set_point_count(chart, static_cast<uint32_t>(kBins));
  const int steps = std::clamp(static_cast<int>(std::lround((plot.scale.high - plot.scale.low) / plot.scale.step)), 1, 12);
  lv_chart_set_div_line_count(chart, static_cast<uint8_t>(steps + 1), 5);   // the two borders count: a line at every tick
  int factor = 1;
  for (int i = 0; i < def.decimals; ++i) factor *= 10;
  lv_chart_set_axis_range(chart, LV_CHART_AXIS_PRIMARY_Y, static_cast<int32_t>(std::lround(plot.scale.low * factor)), static_cast<int32_t>(std::lround(plot.scale.high * factor)));

  // the levels first, so that the readings are drawn over them
  for (const LevelLine& line : plot.lines) {
    lv_chart_series_t* flat = lv_chart_add_series(chart, lv_color_hex(line.bad ? 0xB91C1C : 0xB7791F), LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_set_all_values(chart, flat, static_cast<int32_t>(std::lround(line.value * factor)));
  }
  for (std::size_t s = 0; s < def.series_count; ++s) {
    lv_chart_series_t* series = lv_chart_add_series(chart, lv_color_hex(def.series[s].colour), LV_CHART_AXIS_PRIMARY_Y);
    for (std::size_t bin = 0; bin < kBins; ++bin) {
      const Reading& value = plot.bins[s][bin];
      lv_chart_set_series_value_by_id(chart, series, static_cast<uint32_t>(bin), value ? static_cast<int32_t>(std::lround(*value * factor)) : LV_CHART_POINT_NONE);
    }
  }
  lv_chart_refresh(chart);

  // the ticks of the vertical axis, on the lines of the grid
  for (int i = 0; i <= steps; ++i) {
    const double value = plot.scale.low + (plot.scale.high - plot.scale.low) * i / steps;
    const int y = kChartY + kChartH - (kChartH * i) / steps;
    label(g_content, 2, y - 10, kChartX - 8, format_axis(value, def.decimals), Size::kSmall, kSoft, LV_TEXT_ALIGN_RIGHT);
  }
  // the levels, named by their value at the right edge
  for (const LevelLine& line : plot.lines) {
    const double share = (line.value - plot.scale.low) / (plot.scale.high - plot.scale.low);
    if (share < 0 || share > 1) continue;
    const int y = kChartY + kChartH - static_cast<int>(share * kChartH);
    label(g_content, kChartX + kChartW - 120, y - 22 < kChartY ? y + 2 : y - 22, 112, format_axis(line.value, def.decimals) + " " + def.unit, Size::kSmall, line.bad ? 0xFCA5A5 : 0xFCD34D, LV_TEXT_ALIGN_RIGHT);
  }
  // the ticks of the time axis: how long before the newest reading
  for (int i = 0; i <= 4; ++i) {
    const double share = i / 4.0;
    const std::int64_t age = static_cast<std::int64_t>((1.0 - share) * static_cast<double>(plot.window.span()));
    int x = kChartX + static_cast<int>(share * kChartW) - 50;
    x = std::clamp(x, 0, kWidth - 100);
    label(g_content, x, kChartY + kChartH + 6, 100, age_text(age, word("chart_now")), Size::kSmall, kSoft, LV_TEXT_ALIGN_CENTER);
  }
}

void page_history() {
  std::string node, device;
  if (!history_subject(node, device)) return g_history_inverter ? page_inverters() : page_batteries();
  const ChartDef& def = chart_def(g_chart);

  button(g_content, 12, 6, 130, 48, word("back"), kPanelHigh, g_history_inverter ? on_back_inverter_charts : on_back, 0);
  label(g_content, 156, 12, 520, word("charts") + " - " + (g_history_bank ? word("bank_title") : node + " / " + device), Size::kNormal);
  for (std::size_t i = 0; i < kRangeMinutes.size(); ++i) {   // five ranges side by side, the last ending 8 px from the right edge of the 1024 px screen
    const bool here = i == g_range;
    const int minutes = kRangeMinutes[i];
    const std::string shown = range_in_days(minutes) ? text::fill(word("range_days"), std::to_string(minutes / 1440)) : text::fill(word("range_hours"), std::to_string(minutes / 60));
    button(g_content, 690 + static_cast<int>(i) * 66, 6, 62, 48, shown, here ? kAccent : kPanel, on_range, static_cast<std::intptr_t>(i), Size::kSmall, here ? kBack : kInk);
  }
  // the chart of the panel inputs, the last of an inverter, only for one that has two
  const bool two = g_history_inverter && two_inputs(g_state.snapshot.inverters[g_inverter]);
  const std::size_t tabs = !g_history_inverter ? kChartCount : two ? kInverterChartCount : kInverterChartCount - 1;
  for (std::size_t i = 0; i < tabs; ++i) {
    const ChartDef& shown = g_history_inverter ? inverter_chart_defs()[i] : chart_defs()[i];
    const bool here = shown.id == g_chart;
    lv_obj_t* tab = button(g_content, 8 + static_cast<int>(i) * 144, 62, 140, 44, word(std::string_view(shown.word) == "soc" ? "chart_soc" : shown.word), here ? kAccent : kPanel, on_chart_pick, static_cast<std::intptr_t>(shown.id), Size::kSmall, here ? kBack : kInk);
    lv_obj_set_style_border_width(tab, here ? 0 : 1, 0);
    lv_obj_set_style_border_color(tab, lv_color_hex(kOutline), 0);
  }

  const bool have = history_is_current() && !g_history.empty();
  g_plot = have ? make_plot(g_history, g_chart, range_minutes(), g_zoom, g_state.limits) : Plot{};
  if (!have || !g_plot.any) {
    // nothing to draw: say why, in the place of the chart
    box(g_content, kChartX, kChartY, kChartW, kChartH, kPanel, 8);
    const bool waiting = g_history_loading && !g_history_failed;
    const char* key = !g_actions.history_take ? "history_refused" : g_history_failed ? history_error_key(g_history_result) : waiting || !history_is_current() ? "history_loading" : "history_empty";
    paragraph(g_content, kChartX + 40, kChartY + 90, kChartW - 80, word(key), Size::kNormal, g_history_failed ? kWarn : kSoft);
  } else {
    draw_chart(g_plot, def);
    // the stretch of a zoom that holds no reading is told, not left blank
    g_cursor_mark = box(g_content, kChartX, kChartY, 2, kChartH, kInk, 0);
    lv_obj_add_flag(g_cursor_mark, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(g_cursor_mark, LV_OBJ_FLAG_CLICKABLE);
  }

  // the legend: the colour of each series with its last, lowest and highest value in the window shown
  for (std::size_t s = 0; s < def.series_count; ++s) {
    const int y = 398 + static_cast<int>(s) * 28;
    box(g_content, 12, y + 4, 14, 14, def.series[s].colour, 3);
    const Stats& stats = g_plot.stats[s];
    std::string line = word(def.series[s].word);
    if (stats.any)
      line += "   " + word("last") + " " + format_axis(stats.last, def.decimals) + "   " + word("min") + " " + format_axis(stats.min, def.decimals) + "   " + word("max") + " " + format_axis(stats.max, def.decimals) + " " + def.unit;
    label(g_content, 36, y, 660, line, Size::kSmall, kInk);
  }
  // the zoom: more, less, towards the past, towards now (symbols, so that they read the same in every language)
  static const char* const symbols[] = {LV_SYMBOL_PLUS, LV_SYMBOL_MINUS, LV_SYMBOL_LEFT, LV_SYMBOL_RIGHT};
  const bool can_in = g_zoom.level < kMaxZoom, can_out = g_zoom.level > 0, can_older = g_zoom.pan < max_pan(g_zoom.level), can_newer = g_zoom.pan > 0;
  const bool enabled[] = {can_in, can_out, can_older, can_newer};
  for (int i = 0; i < 4; ++i) {
    lv_obj_t* zoom = button(g_content, 712 + i * 76, 392, 68, 52, "", enabled[i] ? kPanelHigh : kPanel, on_zoom, static_cast<std::intptr_t>(i));
    if (!enabled[i]) lv_obj_remove_flag(zoom, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t* icon = lv_label_create(zoom);
    lv_obj_set_style_text_font(icon, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(icon, lv_color_hex(enabled[i] ? kInk : kOutline), 0);
    lv_label_set_text(icon, symbols[i]);
    lv_obj_center(icon);
  }
  // the line at the bottom: what the finger reads, or why the chart is old or missing, or the hint
  std::string note = word("touch_hint");
  std::uint32_t note_colour = kSoft;
  if (g_history_failed && have) {
    note = word(history_error_key(g_history_result));
    note_colour = kWarn;
  }
  g_cursor_label = label(g_content, 12, 446, 1000, note, Size::kSmall, note_colour);
  if (have && g_plot.any && g_cursor_fraction >= 0) {
    lv_obj_set_style_text_color(g_cursor_label, lv_color_hex(kInk), 0);
    show_cursor();
  }
}

// One small chart of the cells page: the name and the latest value above, the line of the history on the shared scale, and the lowest and highest value under it. A cell whose
// latest voltage is outside the limits of the screen has a red name and value, a border of its own colour and an icon (it is never told by colour alone).
void draw_cell_tile(int x, int y, const CellTile& tile, const CellPlots& plots) {
  const bool heat = tile.temperature;
  const int decimals = heat ? 1 : 3;
  const char* unit = heat ? " \xC2\xB0" "C" : " V";
  lv_obj_t* card = box(g_content, x, y, kCellTileW, kCellTileH, kPanel, 8);
  if (tile.fault) {
    lv_obj_set_style_border_width(card, 2, 0);
    lv_obj_set_style_border_color(card, lv_color_hex(kAlarm), 0);
  }
  label(card, 8, 3, 124, heat ? word("temperature") : word("cell_one") + " " + std::to_string(tile.cell + 1), Size::kSmall, tile.fault ? kAlarm : kSoft);
  label(card, 132, 3, 82, tile.stats.any ? format_axis(tile.stats.last, decimals) + unit : std::string("--"), Size::kSmall, tile.fault ? kAlarm : kInk, LV_TEXT_ALIGN_RIGHT);
  if (tile.fault) mark(card, 214, 0, 28, Level::kAlarm, false);

  lv_obj_t* chart = lv_chart_create(card);
  lv_obj_set_pos(chart, 4, 26);
  lv_obj_set_size(chart, kCellTileW - 8, 34);
  lv_obj_set_style_bg_opa(chart, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(chart, 0, 0);
  lv_obj_set_style_radius(chart, 0, 0);
  lv_obj_set_style_pad_all(chart, 0, 0);
  lv_obj_set_style_line_color(chart, lv_color_hex(kOutline), LV_PART_MAIN);
  lv_obj_set_style_line_width(chart, 1, LV_PART_MAIN);
  lv_obj_set_style_line_width(chart, 2, LV_PART_ITEMS);
  lv_obj_set_style_width(chart, 0, LV_PART_INDICATOR);   // a line without a dot at each point
  lv_obj_set_style_height(chart, 0, LV_PART_INDICATOR);
  lv_obj_remove_flag(chart, LV_OBJ_FLAG_CLICKABLE);
  lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
  lv_chart_set_point_count(chart, static_cast<uint32_t>(kBins));
  lv_chart_set_div_line_count(chart, 3, 0);
  const Scale& scale = heat ? plots.temperature : plots.volts;
  const int factor = heat ? 10 : 1000;
  lv_chart_set_axis_range(chart, LV_CHART_AXIS_PRIMARY_Y, static_cast<int32_t>(std::lround(scale.low * factor)), static_cast<int32_t>(std::lround(scale.high * factor)));
  if (!heat) {   // the limits of a cell first, so that the line is drawn over them
    for (const LevelLine& line : plots.lines) {
      lv_chart_series_t* flat = lv_chart_add_series(chart, lv_color_hex(line.bad ? 0xB91C1C : 0xB7791F), LV_CHART_AXIS_PRIMARY_Y);
      lv_chart_set_all_values(chart, flat, static_cast<int32_t>(std::lround(line.value * factor)));
    }
  }
  lv_chart_series_t* series = lv_chart_add_series(chart, lv_color_hex(heat ? kColourBad : tile.fault ? kAlarm : kAccent), LV_CHART_AXIS_PRIMARY_Y);
  for (std::size_t bin = 0; bin < tile.bins.size(); ++bin) {
    const Reading& value = tile.bins[bin];
    lv_chart_set_series_value_by_id(chart, series, static_cast<uint32_t>(bin), value ? static_cast<int32_t>(std::lround(*value * factor)) : LV_CHART_POINT_NONE);
  }
  lv_chart_refresh(chart);
  if (tile.stats.any)
    label(card, 8, 62, 224, word("min") + " " + format_axis(tile.stats.min, decimals) + "   " + word("max") + " " + format_axis(tile.stats.max, decimals), Size::kSmall, kSoft);
}

void page_cell_charts() {
  if (g_battery >= g_state.snapshot.batteries.size()) return page_batteries();
  const Battery& battery = g_state.snapshot.batteries[g_battery];
  const Module* module = nullptr;
  for (const Module& candidate : battery.stack)
    if (candidate.n == g_module) module = &candidate;
  if (module == nullptr) return page_batteries();
  lv_obj_add_flag(g_content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(g_content, LV_DIR_VER);

  const bool have = cells_are_current() && !g_cells_history.empty();
  const CellPlots plots = have ? make_cell_plots(g_cells_history, range_minutes(), g_state.limits) : CellPlots{};
  button(g_content, 12, 6, 130, 48, word("back"), kPanelHigh, on_back_cell_charts, 0);
  label(g_content, 156, 6, 464, word("cell_charts") + " - " + word("module") + " " + std::to_string(module->n), Size::kSmall, kInk);
  const bool old_picture = g_cells_failed && have;   // the old picture says why it is old; otherwise the line says what the charts are
  label(g_content, 156, 30, 464, word(old_picture ? history_error_key(g_cells_result) : "cell_charts_help"), Size::kSmall, old_picture ? kWarn : kSoft);
  for (std::size_t i = 0; i < kRangeMinutes.size(); ++i) {   // the same five ranges as the charts of the stack, the last ending 8 px from the right edge
    const bool here = i == g_range;
    const int minutes = kRangeMinutes[i];
    const std::string shown = range_in_days(minutes) ? text::fill(word("range_days"), std::to_string(minutes / 1440)) : text::fill(word("range_hours"), std::to_string(minutes / 60));
    button(g_content, 630 + static_cast<int>(i) * 76, 6, 74, 48, shown, here ? kAccent : kPanel, on_cells_range, static_cast<std::intptr_t>(i), Size::kSmall, here ? kBack : kInk);
  }
  if (!have || !plots.any) {
    // nothing to draw: say why, in the place of the charts
    box(g_content, 12, 62, 1000, 300, kPanel, 8);
    const bool waiting = g_cells_loading && !g_cells_failed;
    const char* key = !g_actions.cell_history_take ? "history_refused" : g_cells_failed ? history_error_key(g_cells_result) : waiting || !cells_are_current() ? "history_loading" : "history_empty";
    paragraph(g_content, 52, 150, 920, word(key), Size::kNormal, g_cells_failed ? kWarn : kSoft);
    return;
  }
  for (std::size_t i = 0; i < plots.tiles.size(); ++i)
    draw_cell_tile(12 + static_cast<int>(i % 4) * (kCellTileW + kCellTileGap), 62 + static_cast<int>(i / 4) * (kCellTileH + 4), plots.tiles[i], plots);
}

// The energy page: the totals the server counted over the view, and one figure at a time as bars (kWh, from zero). Nothing is worked out here: the sums, the estimate of the grid and the
// self-sufficiency are the server's.
// What belongs to what in the energy installation, as the server says and ARMOR Studio declares it: read only.
void page_topology() {
  lv_obj_add_flag(g_content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(g_content, LV_DIR_VER);
  button(g_content, 12, 8, 130, 48, word("back"), kPanelHigh, on_nav, static_cast<std::intptr_t>(Page::kFlow), Size::kSmall);
  label(g_content, 156, 20, 850, word("ehi_title"), Size::kSmall);
  if (g_topology_known == 0) {
    const bool waiting = g_topology_loading && !g_topology_failed;
    const char* key = g_topology_failed ? history_error_key(g_topology_result) : waiting ? "history_loading" : "history_refused";
    paragraph(g_content, 52, 150, 920, word(key), Size::kNormal, g_topology_failed ? kWarn : kSoft);
    return;
  }
  int y = 66;
  const auto line = [&y](const std::string& text, std::uint32_t colour, int x = 16, Size size = Size::kSmall, int step = 30) {
    label(g_content, x, y, 1008 - x, text, size, colour);
    y += step;
  };
  if (g_topology_failed) line(word(history_error_key(g_topology_result)), kWarn);
  line(g_topology.since.empty() ? word("ehi_none") : text::fill(word("ehi_since"), g_topology.since), kSoft);
  if (!g_topology.inverters.empty()) line(word("ehi_inverters"), kAccent, 16, Size::kNormal, 38);
  for (const TopologyPlace& place : g_topology.inverters) {
    line(place.name, kInk, 32);
    for (std::size_t i = 0; i < place.members.size(); ++i) line(place.members[i] + "  (" + word(i == 0 ? "ehi_principal" : "ehi_backup") + ")", kSoft, 56);
  }
  if (!g_topology.groups.empty()) line(word("ehi_groups"), kAccent, 16, Size::kNormal, 38);
  for (const TopologyPlace& place : g_topology.groups) {
    std::string with;
    for (const std::string& name : place.works_with) with += (with.empty() ? "" : ", ") + name;
    line(place.name + (with.empty() ? std::string() : "  -  " + text::fill(word("ehi_works_with"), with)), kInk, 32);
    for (const std::string& member : place.members) line(member, kSoft, 56);
  }
  line(word("ehi_loose"), kAccent, 16, Size::kNormal, 38);
  if (g_topology.loose.empty()) line(word("ehi_loose_none"), kSoft, 32);
  for (const TopologyLoose& loose : g_topology.loose) line(loose.source, kInk, 32);
  for (const TopologyWarning& warning : g_topology.warnings)
    line(word("ehi_warn_" + warning.code) + ": " + warning.source + (warning.was.empty() ? std::string() : "  <  " + warning.was), kWarn, 16);
}

void page_energy() {
  const bool have = energy_is_current() && !g_energy_history.empty();
  const EnergyRangeDef& def = energy_ranges()[g_energy_view];
  button(g_content, 12, 6, 130, 48, word("back"), kPanelHigh, on_back_energy, 0);
  label(g_content, 156, 6, 610, word("energy_page"), Size::kSmall, kInk);
  const bool old_picture = g_energy_failed && have;
  const std::string second = old_picture ? word(history_error_key(g_energy_result)) : have ? word("energy_counted") + " " + std::to_string(g_energy_history.coverage_pct) + " %" : std::string();
  label(g_content, 156, 30, 610, second, Size::kSmall, old_picture ? kWarn : kSoft);
  for (std::size_t i = 0; i < kEnergyRangeCount; ++i) {
    const bool here = i == g_energy_view;
    const int minutes = energy_range_minutes(i);
    const std::string shown = minutes > 1440 ? text::fill(word("range_days"), std::to_string(minutes / 1440)) : text::fill(word("range_hours"), std::to_string(minutes / 60));
    button(g_content, 782 + static_cast<int>(i) * 76, 6, 74, 48, shown, here ? kAccent : kPanel, on_energy_view, static_cast<std::intptr_t>(i), Size::kSmall, here ? kBack : kInk);
  }
  if (!have) {
    box(g_content, 12, 62, 1000, 300, kPanel, 8);
    const bool waiting = g_energy_loading && !g_energy_failed;
    const char* key = !g_actions.energy_take ? "history_refused" : g_energy_failed ? history_error_key(g_energy_result) : waiting || !energy_is_current() ? "history_loading" : "energy_empty";
    paragraph(g_content, 52, 150, 920, word(key), Size::kNormal, g_energy_failed ? kWarn : kSoft);
    return;
  }
  const EnergyHistory& history = g_energy_history;
  const auto total = [&history](EnergyField field) { return format_energy(history.totals[static_cast<std::size_t>(field)]); };
  stat(g_content, 12, 60, 328, word("solar_power"), total(EnergyField::kPv), kSun);
  stat(g_content, 348, 60, 328, word("load_power"), total(EnergyField::kLoad));
  stat(g_content, 684, 60, 328, word("self_sufficiency"), format_percent(history.self_sufficiency_pct), kOk);
  stat(g_content, 12, 128, 328, word("energy_in"), total(EnergyField::kCharge));
  stat(g_content, 348, 128, 328, word("energy_out"), total(EnergyField::kDischarge));
  stat(g_content, 684, 128, 328, word("grid") + " (" + word("energy_estimated") + ")", total(EnergyField::kGridImport));
  for (std::size_t i = 0; i < kEnergyTabCount; ++i) {
    const bool here = i == g_energy_tab;
    button(g_content, 12 + static_cast<int>(i) * 201, 198, 193, 40, word(energy_tabs()[i].word), here ? kAccent : kPanel, on_energy_tab, static_cast<std::intptr_t>(i), Size::kSmall, here ? kBack : kInk);
  }
  const EnergyTab& tab = energy_tabs()[g_energy_tab];
  const EnergyPlot plot = make_energy_plot(history, g_energy_tab);
  lv_obj_t* chart = lv_chart_create(g_content);
  lv_obj_set_pos(chart, kEnergyLeft, kEnergyTop);
  lv_obj_set_size(chart, kEnergyW, kEnergyH);
  lv_obj_set_style_bg_color(chart, lv_color_hex(kPanel), 0);
  lv_obj_set_style_bg_opa(chart, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(chart, 0, 0);
  lv_obj_set_style_radius(chart, 6, 0);
  lv_obj_set_style_pad_all(chart, 4, 0);
  lv_obj_set_style_line_color(chart, lv_color_hex(kOutline), LV_PART_MAIN);
  lv_obj_set_style_line_width(chart, 1, LV_PART_MAIN);
  lv_obj_set_style_pad_column(chart, 2, LV_PART_ITEMS);
  lv_obj_remove_flag(chart, LV_OBJ_FLAG_CLICKABLE);
  lv_chart_set_type(chart, LV_CHART_TYPE_BAR);
  lv_chart_set_point_count(chart, static_cast<uint32_t>(plot.kwh.size()));
  lv_chart_set_div_line_count(chart, 3, 0);
  lv_chart_set_axis_range(chart, LV_CHART_AXIS_PRIMARY_Y, static_cast<int32_t>(std::lround(plot.scale.low * 100)), static_cast<int32_t>(std::lround(plot.scale.high * 100)));
  lv_chart_series_t* series = lv_chart_add_series(chart, lv_color_hex(tab.colour), LV_CHART_AXIS_PRIMARY_Y);
  for (std::size_t bar = 0; bar < plot.kwh.size(); ++bar)
    lv_chart_set_series_value_by_id(chart, series, static_cast<uint32_t>(bar), plot.kwh[bar] ? static_cast<int32_t>(std::lround(*plot.kwh[bar] * 100)) : LV_CHART_POINT_NONE);
  lv_chart_refresh(chart);
  // the scale on the left (kWh), and the time under the bars: how long before now the first and the last period are
  label(g_content, 2, kEnergyTop, 82, format_axis(plot.scale.high, 1), Size::kSmall, kSoft, LV_TEXT_ALIGN_RIGHT);
  label(g_content, 2, kEnergyTop + kEnergyH / 2 - 11, 82, format_axis((plot.scale.high + plot.scale.low) / 2, 1), Size::kSmall, kSoft, LV_TEXT_ALIGN_RIGHT);
  label(g_content, 2, kEnergyTop + kEnergyH - 22, 82, format_axis(plot.scale.low, 1), Size::kSmall, kSoft, LV_TEXT_ALIGN_RIGHT);
  const std::int64_t span_ms = static_cast<std::int64_t>(def.bucket_hours) * def.buckets * 3600000;
  label(g_content, kEnergyLeft, kEnergyTop + kEnergyH + 4, 220, age_text(span_ms, word("chart_now")), Size::kSmall, kSoft);
  label(g_content, kEnergyLeft + kEnergyW / 2 - 110, kEnergyTop + kEnergyH + 4, 220, age_text(span_ms / 2, word("chart_now")), Size::kSmall, kSoft, LV_TEXT_ALIGN_CENTER);
  label(g_content, kEnergyLeft + kEnergyW - 220, kEnergyTop + kEnergyH + 4, 220, word("chart_now"), Size::kSmall, kSoft, LV_TEXT_ALIGN_RIGHT);
  std::string caption = word(tab.word) + ": " + format_energy(history.totals[static_cast<std::size_t>(tab.field)]);
  if (tab.estimated) caption += "  (" + word("energy_estimated") + ")";
  label(g_content, 12, kEnergyTop + kEnergyH + 30, 1000, caption, Size::kSmall, kInk);
}

void page_detail() {
  if (g_battery >= g_state.snapshot.batteries.size()) return page_batteries();
  const Battery& battery = g_state.snapshot.batteries[g_battery];
  const Module* module = nullptr;
  for (const Module& candidate : battery.stack)
    if (candidate.n == g_module) module = &candidate;
  if (module == nullptr) return page_batteries();
  lv_obj_add_flag(g_content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(g_content, LV_DIR_VER);

  const Level level = battery.stale ? Level::kWarn : module_level(*module, g_state.limits);
  button(g_content, 12, 8, 130, 52, word("back"), kPanelHigh, on_back_detail, 0);
  button(g_content, 820, 8, 192, 52, word("cells"), kPanelHigh, on_detail_cells, 0, Size::kSmall);
  label(g_content, 160, 8, 470, word("details") + " - " + word("module") + " " + std::to_string(module->n) + " - " + battery.node + " / " + battery.device, Size::kNormal);
  std::string who = maker_text(module->maker.name.empty() ? stack_maker(battery) : module->maker, word("deduced"));
  if (!module->model.empty()) who += (who.empty() ? "" : " - ") + module->model;
  if (!module->state.empty()) who += (who.empty() ? "" : " - ") + module->state;
  label(g_content, 160, 40, 470, who, Size::kSmall, kSoft);
  mark(g_content, 640, 22, 170, level);

  // the facts, as the detail of a battery in Studio gives them
  const int w = 152;
  const std::optional<CellStats> stats = cell_stats(module->cells_v, module->cells_unread);
  const auto at = [&](int column) { return 12 + column * (w + 8); };
  stat(g_content, at(0), 72, w, word("soc"), format_percent(module->soc_percent));
  stat(g_content, at(1), 72, w, word("voltage"), format_value(module->voltage_v, 2, "V"));
  stat(g_content, at(2), 72, w, word("current"), format_value(module->current_a, 2, "A"));
  stat(g_content, at(3), 72, w, word("temperature"), format_value(module->temperature_c, 1, "\xC2\xB0" "C"));
  stat(g_content, at(4), 72, w, word("spread"), stats ? std::to_string(stats->delta_mv) + " mV" : std::string("--"), stats && stats->delta_mv >= g_state.limits.spread_warn_mv ? kWarn : kInk);
  stat(g_content, at(5), 72, w, word("health"), format_percent(module->health_percent));
  std::string capacity = format_value(module->capacity_ah, 1, "Ah");
  if (module->full_capacity_ah) capacity += " / " + format_value(module->full_capacity_ah, 0, "Ah");
  stat(g_content, at(0), 142, w * 2 + 8, word("capacity"), capacity);
  stat(g_content, at(2), 142, w, word("cycles"), module->cycles ? format_number(*module->cycles, 0) : std::string("--"));
  stat(g_content, at(3), 142, w * 2 + 8, word("cells"), stats ? format_number(stats->min_v, 3) + " - " + format_number(stats->max_v, 3) + " V" : std::string("--"));
  stat(g_content, at(5), 142, w, word("modules"), std::to_string(battery.stack.size()));
  int y = 214;
  if (!module->sensors.empty()) {   // every sensor with what it measures: the board, each group of cells, the transistors
    std::string sensors;
    for (const TemperatureSensor& sensor : module->sensors)
      sensors += (sensors.empty() ? "" : "   ") + word(sensor_key(sensor)) + (sensor.label.empty() ? "" : " " + sensor.label) + ": " + format_value(sensor.c, 1, "\xC2\xB0" "C") +
                 (!sensor.state.empty() && sensor.state != "Normal" ? " (" + sensor.state + ")" : std::string());
    if (module->temperature_low_c && module->temperature_high_c)
      sensors += "   " + word("temp_range") + ": " + format_value(module->temperature_low_c, 1, "") + " / " + format_value(module->temperature_high_c, 1, "\xC2\xB0" "C");
    lv_obj_t* line = paragraph(g_content, 16, y, 990, sensors, Size::kSmall, kSoft);
    lv_obj_set_style_text_align(line, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_update_layout(line);
    y += std::max(32, static_cast<int>(lv_obj_get_height(line)) + 6);
  } else if (!module->temperatures_c.empty()) {
    std::string sensors;
    for (std::size_t i = 0; i < module->temperatures_c.size(); ++i) sensors += (i == 0 ? "" : "   ") + std::to_string(i + 1) + ": " + format_value(module->temperatures_c[i], 1, "\xC2\xB0" "C");
    label(g_content, 16, y, 990, word("temperature") + "   " + sensors, Size::kSmall, kSoft);
    y += 32;
  }
  if (!battery.mix_notes.empty()) {   // what the shared rules say is wrong with the mix of the stack
    std::string notes;
    for (const std::string& note : battery.mix_notes) notes += (notes.empty() ? "" : "  /  ") + word("mix_" + note);
    label(g_content, 16, y, 990, notes, Size::kSmall, kWarn);
    y += 32;
  }
  // every cell, with what is said of it: balancing (*), poor health (!), not read (--)
  for (std::size_t c = 0; c < module->cells_v.size(); ++c) {
    const int x = 12 + static_cast<int>(c % 8) * 126, cell_y = y + static_cast<int>(c / 8) * 54;
    const bool unread = is_unread(module->cells_unread, c);
    const bool poor = std::find(module->soh_abnormal.begin(), module->soh_abnormal.end(), static_cast<int>(c)) != module->soh_abnormal.end();
    const bool balancing = module->balancing_known && std::find(module->cells_balancing.begin(), module->cells_balancing.end(), static_cast<int>(c)) != module->cells_balancing.end();
    const Level own = unread ? Level::kFault : cell_level(module->cells_v[c], g_state.limits);
    lv_obj_t* cell = box(g_content, x, cell_y, 120, 48, kPanel, 8);
    label(cell, 6, 2, 108, std::to_string(c + 1) + (balancing ? " *" : "") + (poor ? " !" : ""), Size::kSmall, poor ? kWarn : balancing ? 0xF5B942 : kSoft);
    label(cell, 6, 24, 108, unread ? std::string("--") : format_number(module->cells_v[c], 3) + " V", Size::kSmall, own >= Level::kAlarm ? kAlarm : own == Level::kWarn || poor ? kWarn : kInk);
  }
  if (!module->cells_v.empty()) y += static_cast<int>((module->cells_v.size() + 7) / 8) * 54 + 4;
  // what the battery says is not normal
  for (const BatteryState& state : module->states) {
    const Level own = state_level(state);
    mark(g_content, 16, y, 40, own, false);
    label(g_content, 60, y + 2, 940, std::string(word(own == Level::kFault ? "bms_fault" : own == Level::kAlarm ? "bms_protect" : "bms_notice")) + ": " + state.column + " " + state.word + (state.cell >= 0 ? " (" + word("cells") + " " + std::to_string(state.cell + 1) + ")" : std::string()), Size::kSmall, colour_of(own));
    y += 34;
  }

  y = draw_facts(y, module->facts);
  y = draw_facts(y, battery.facts);

  // the counters of protections and errors, the severe ones first; one above zero is marked with an icon as well as a colour
  y += 6;
  label(g_content, 16, y, 400, word("counters"), Size::kNormal, kSoft);
  y += 38;
  const std::vector<CounterLine> lines = counter_lines(module->counters);
  if (lines.empty()) {
    paragraph(g_content, 112, y + 10, 800, word("no_counters"), Size::kNormal, kSoft);
    y += 70;
  }
  for (std::size_t i = 0; i < lines.size(); ++i) {
    const int x = 12 + static_cast<int>(i % 3) * 336, row_y = y + static_cast<int>(i / 3) * 42;
    lv_obj_t* row = box(g_content, x, row_y, 328, 36, kPanelHigh, 8);
    if (lines[i].raised) mark(row, 4, 4, 34, Level::kWarn, false);
    label(row, lines[i].raised ? 40 : 12, 7, 200, lines[i].label, Size::kSmall, lines[i].raised ? kWarn : kInk);
    label(row, 236, 7, 82, format_number(lines[i].value, 0), Size::kSmall, lines[i].raised ? kWarn : kSoft, LV_TEXT_ALIGN_RIGHT);
  }
  if (!lines.empty()) y += static_cast<int>((lines.size() + 2) / 3) * 42;
  box(g_content, 12, y + 8, 1, 1, kBack, 0);   // room under the last row, so that it can be scrolled clear of the navigation bar
}

void page_inverter_detail() {
  if (g_inverter >= g_state.snapshot.inverters.size()) return page_inverters();
  const Inverter& inverter = g_state.snapshot.inverters[g_inverter];
  lv_obj_add_flag(g_content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(g_content, LV_DIR_VER);
  button(g_content, 12, 8, 130, 52, word("back"), kPanelHigh, on_back_inverter, 0);
  label(g_content, 160, 8, 640, inverter.node + " / " + inverter.device, Size::kNormal);
  const std::string maker = maker_text(inverter.maker, word("deduced"));
  label(g_content, 160, 40, 640, (maker.empty() ? std::string() : maker + " - ") + (inverter.stale ? word("device_old") : word(mode_key(shown_mode(inverter)))), Size::kSmall, inverter.mode == "fault" ? kAlarm : kSoft);
  mark(g_content, 668, 22, 150, inverter_level(inverter));
  button(g_content, 828, 8, 184, 52, word("charts"), kPanelHigh, on_open_inverter_charts, 0, Size::kSmall);
  std::string warnings;
  for (const std::string& warning : inverter.warnings) warnings += (warnings.empty() ? "" : ", ") + warning;
  lv_obj_t* told = paragraph(g_content, 16, 76, 984, word("warnings") + ": " + (warnings.empty() ? word("none") : warnings), Size::kSmall, warnings.empty() ? kSoft : kWarn);
  lv_obj_set_style_text_align(told, LV_TEXT_ALIGN_LEFT, 0);
  lv_obj_update_layout(told);
  int below = 76 + static_cast<int>(lv_obj_get_height(told)) + 8;
  stat(g_content, 12, below, 496, word("supply"), supply_text(inverter), kAccent);
  stat(g_content, 516, below, 496, word("x_output_priority"), priority_text(inverter));
  const int y = draw_facts(below + 74, inverter.facts);
  box(g_content, 12, y + 8, 1, 1, kBack, 0);
}

void page_inverters() {
  lv_obj_add_flag(g_content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(g_content, LV_DIR_VER);
  int y = 8;
  int place = 0;
  for (const Inverter& inverter : g_state.snapshot.inverters) {
    if (place++ == g_jump_to) g_jump_y = y - 8;
    lv_obj_t* panel = card(g_content, 12, y, 1000, 440);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(panel, on_open_inverter, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<std::intptr_t>(place - 1)));
    const std::string maker = maker_text(inverter.maker, word("deduced"));
    const std::uint32_t tint = inverter.stale ? kWarn : inverter.mode == "fault" ? kAlarm : kSun;
    badge(panel, 16, 14, 56, LV_SYMBOL_CHARGE, tint);
    inverter_activity(panel, 60, 54, inverter);
    label(panel, 88, 10, 690, inverter.node + " / " + inverter.device, Size::kNormal, kInk);
    label(panel, 88, 44, 690, (maker.empty() ? std::string() : maker + " - ") + (inverter.stale ? word("device_old") : word(mode_key(shown_mode(inverter)))), Size::kSmall, inverter.mode == "fault" ? kAlarm : kSoft);
    mark(panel, 640, 18, 160, inverter_level(inverter));
    button(panel, 808, 12, 176, 56, word("details"), kPanelHigh, on_open_inverter, static_cast<std::intptr_t>(place - 1), Size::kSmall);
    // the figures of the inverter, each in its own box: the line and the output, where the house is fed from, each panel input, the battery side
    stat(panel, 16, 76, 318, word("grid"), ac_text(inverter, inverter.grid_v, inverter.grid_hz));
    stat(panel, 342, 76, 318, word("output"), format_value(ac_figure(inverter, inverter.out_v), 0, "V") + "  " + format_current(output_current(inverter)) + "  " + format_value(ac_figure(inverter, inverter.out_hz), 1, "Hz"));
    stat(panel, 668, 76, 316, word("load_power"), format_power(inverter.out_w));
    stat(panel, 16, 142, 480, word("supply"), supply_text(inverter), kAccent);
    stat(panel, 504, 142, 480, word("x_output_priority"), priority_text(inverter));
    if (two_inputs(inverter)) {
      stat(panel, 16, 208, 318, word("pv") + " 1", input_text(inverter.pv_v, inverter.pv_a, first_input_w(inverter)), kSun);
      stat(panel, 342, 208, 318, word("pv") + " 2", input_text(inverter.pv2_v, inverter.pv2_a, inverter.pv2_w), kSun);
      stat(panel, 668, 208, 316, word("pv_total"), format_power(inverter.pv_w), kSun);
    } else {
      stat(panel, 16, 208, 646, word("pv"), input_text(inverter.pv_v, inverter.pv_a, inverter.pv_w), kSun);
      stat(panel, 668, 208, 316, word("pv_total"), format_power(inverter.pv_w), kSun);
    }
    stat(panel, 16, 274, 318, word("battery_power"), format_value(inverter.battery_v, 1, "V") + (inverter.battery_percent ? "  " + format_percent(inverter.battery_percent) : std::string()), kAccent);
    stat(panel, 342, 274, 318, word("current"), format_value(inverter.battery_a, 1, "A"), kAccent);
    stat(panel, 668, 274, 316, word("heatsink"), format_value(inverter.heatsink_c, 0, "°C"));
    lv_obj_t* load = box(panel, 16, 340, 968, 40, kPanelHigh, 10);
    label(load, 10, 4, 400, word("load_percent"), Size::kSmall, kSoft);
    label(load, 788, 2, 170, format_percent(inverter.load_percent), Size::kNormal, kInk, LV_TEXT_ALIGN_RIGHT);
    meter(load, 10, 28, 948, 8, inverter.load_percent, inverter.load_percent && *inverter.load_percent >= 90 ? kWarn : kAccent);
    std::string warnings;
    for (const std::string& warning : inverter.warnings) warnings += (warnings.empty() ? "" : ", ") + warning;
    label(panel, 16, 386, 970, word("warnings") + ": " + (warnings.empty() ? word("none") : warnings), Size::kSmall, warnings.empty() ? kSoft : kWarn);
    // what the inverter counts itself, only when it said it
    const auto counted = [](const std::string& name, const Reading& today, const Reading& total) {
      return name + ": " + word("energy_today") + " " + format_energy(today) + ", " + word("energy_total") + " " + format_energy(total);
    };
    if (inverter.pv_today_wh || inverter.pv_total_wh) label(panel, 16, 412, 480, counted(word("solar_power"), inverter.pv_today_wh, inverter.pv_total_wh), Size::kSmall, kSun);
    if (inverter.load_today_wh || inverter.load_total_wh) label(panel, 504, 412, 480, counted(word("load_power"), inverter.load_today_wh, inverter.load_total_wh), Size::kSmall, kSoft);
    y += 450;
  }
  if (g_state.snapshot.inverters.empty()) paragraph(g_content, 112, 180, 800, word(g_state.link == Link::kNever ? "waiting" : "no_devices"), Size::kNormal, kSoft);
}

AlarmClock g_alarm_clock;   // since when each alarm has been seen
AlarmItem g_alarm_pick;     // the alarm whose detail is open (page kAlarmDetail); kept whole, so that its detail stays when the alarm clears

// A line of the list touched: the detail of that alarm.
void on_open_alarm(lv_event_t* event) {
  touched();
  const std::vector<AlarmItem> alarms = alarms_of(g_state.snapshot, g_state.limits);
  const std::size_t index = static_cast<std::size_t>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  if (index >= alarms.size()) return;
  g_alarm_pick = alarms[index];
  g_page = Page::kAlarmDetail;
  later();
}

void on_back_alarm(lv_event_t*) {
  touched();
  g_page = Page::kAlarms;
  later();
}

// ---- silencing a battery notice (setting alerts.silence, off by default): a question, then the PIN of the panel account; the server checks both its switch and the PIN ----
std::string g_silence_id;
bool g_silence_want = true;
bool may_silence() { return g_state.alert_silence && g_actions.notice_silence && !g_state.demo && g_state.link == Link::kOnline; }

void on_silence(lv_event_t* event) {
  touched();
  const auto index = static_cast<std::size_t>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  if (!may_silence() || index >= g_state.notices.list.size()) return;
  const Notice& notice = g_state.notices.list[index];
  g_silence_id = silence::id_of(notice.equipment, notice.module);
  if (g_silence_id.empty()) return;
  g_silence_want = notice.quiet != NoticeQuiet::kSilenced;
  if (g_actions.silence_dismiss) g_actions.silence_dismiss();
  g_overlay = Overlay::kSilenceAsk;
  later();
}

void on_silence_answer(lv_event_t* event) {
  touched();
  order::wipe(g_digits);
  g_overlay = reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)) != 0 && may_silence() ? Overlay::kSilencePin : Overlay::kNone;
  later();
}

void on_silence_key(lv_event_t* event) {   // the keys of the PIN pad: 0 to 9, clear (10), ok (11), cancel (12)
  touched();
  const auto key = static_cast<int>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  if (key <= 9) {
    if (g_digits.size() < 10) g_digits += static_cast<char>('0' + key);
  } else if (key == 10) {
    order::wipe(g_digits);
  } else if (key == 11) {
    if (!silence::pin_ok(g_digits)) return;
    if (may_silence()) g_actions.notice_silence(g_silence_id, g_silence_want, g_digits);
    order::wipe(g_digits);
    g_overlay = Overlay::kNone;
  } else {
    order::wipe(g_digits);
    g_overlay = Overlay::kNone;
  }
  later();
}

void page_alarms() {
  lv_obj_add_flag(g_content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(g_content, LV_DIR_VER);
  const std::vector<AlarmItem> alarms = alarms_of(g_state.snapshot, g_state.limits);
  const std::string_view language = text::effective_language(g_state.language);
  int y = 8;
  std::intptr_t index = 0;
  for (const AlarmItem& item : alarms) {
    if (y > 40 * 92) break;
    // where it is (large), what is wrong with the value and its limit, which node says it and for how long; a touch opens all of it
    lv_obj_t* line = box(g_content, 12, y, 1000, 88, kPanel, 8);
    lv_obj_add_flag(line, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(line, on_open_alarm, LV_EVENT_CLICKED, reinterpret_cast<void*>(index++));
    lv_obj_set_style_bg_color(line, lv_color_hex(kPanelHigh), LV_STATE_PRESSED);
    mark(line, 14, 31, 170, item.level);
    label(line, 196, 4, 740, alarm_where(item, language), Size::kNormal);
    label(line, 196, 37, 790, alarm_what(item, language), Size::kSmall, colour_of(item.level));
    label(line, 196, 62, 790, alarm_from(item, g_alarm_clock.age_s(item, lv_tick_get()), language), Size::kSmall, kSoft);
    lv_obj_t* more = lv_label_create(line);   // the sign that a touch opens the detail, beside the first line only
    lv_obj_set_pos(more, 962, 4);
    lv_obj_set_style_text_font(more, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(more, lv_color_hex(kSoft), 0);
    lv_label_set_text(more, LV_SYMBOL_RIGHT);
    y += 94;
  }
  if (alarms.empty()) paragraph(g_content, 112, 180, 800, word(g_state.link == Link::kNever ? "waiting" : "all_quiet"), Size::kNormal, kSoft);
  // The battery notices the server keeps (read only: nothing is acknowledged or silenced from here): the title tells how many there are, and a line each, quiet when the server says the
  // problem is known or silenced. Only when the server answered them; one that did not (an older server, the option off) is not "no notices", so nothing is said.
  const Notices& noticed = g_state.notices;
  if (noticed.known) {
    if (alarms.empty()) y = 250;
    y += 8;
    label(g_content, 12, y, 1000, notices_title(noticed, language), Size::kNormal, notices_new(noticed) > 0 ? kWarn : kSoft);
    y += 44;
    if (const char* said = silence::status_key(g_state.silence); said[0] != '\0') {   // how the last silencing asked here ended
      label(g_content, 12, y, 1000, word(said), Size::kSmall, g_state.silence.stage == silence::Stage::kFailed ? kAlarm : kAccent);
      y += 34;
    }
    if (noticed.list.empty()) paragraph(g_content, 112, y + 10, 800, word("notices_none"), Size::kSmall, kSoft);
    for (const Notice& notice : noticed.list) {
      if (y > 40 * 92) break;
      const bool loud = notice_loud(notice);
      lv_obj_t* line = box(g_content, 12, y, 1000, 66, kPanel, 8);
      const bool order = may_silence() && !silence::id_of(notice.equipment, notice.module).empty();
      label(line, 16, 18, 160, notice_mark(notice, language), Size::kSmall, loud ? kWarn : kSoft);
      label(line, 196, 2, order ? 600 : 790, notice_where(notice, language), Size::kNormal, loud ? kInk : kSoft);
      label(line, 196, 36, order ? 600 : 790, notice_what(notice, language), Size::kSmall, loud ? kWarn : kSoft);
      if (order)
        button(line, 804, 8, 188, 50, word(notice.quiet == NoticeQuiet::kSilenced ? "unsilence_button" : "silence_button"), kPanelHigh, on_silence,
               static_cast<std::intptr_t>(&notice - noticed.list.data()), Size::kSmall);
      y += 72;
    }
  }
}

// The detail of one alarm: how serious it is, the node, the equipment, the battery, the cell, what is wrong, the value, the limit and for how long the screen has seen it.
void page_alarm_detail() {
  lv_obj_add_flag(g_content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(g_content, LV_DIR_VER);
  const std::string_view language = text::effective_language(g_state.language);
  const std::vector<AlarmItem> now = alarms_of(g_state.snapshot, g_state.limits);
  const auto found = std::find_if(now.begin(), now.end(), [](const AlarmItem& item) { return same_alarm(item, g_alarm_pick); });
  const bool gone = found == now.end();
  if (!gone) g_alarm_pick = *found;   // the figures follow the readings while the alarm lasts
  const AlarmItem& item = g_alarm_pick;
  button(g_content, 12, 8, 130, 52, word("back"), kPanelHigh, on_back_alarm, 0);
  label(g_content, 160, 16, 640, word("alarm_detail"), Size::kNormal);
  mark(g_content, 820, 18, 190, item.level);
  const std::vector<AlarmRow> rows = alarm_rows(item, g_alarm_clock.age_s(item, lv_tick_get()), language);
  constexpr int kRow = 36;
  lv_obj_t* panel = box(g_content, 12, 72, 1000, 16 + static_cast<int>(rows.size()) * kRow, kPanel, 8);
  int y = 8;
  for (const AlarmRow& row : rows) {
    const bool strong = std::string_view(row.label) == "alarm_what" || std::string_view(row.label) == "alarm_level";
    label(panel, 20, y + 2, 290, word(row.label), Size::kSmall, kSoft);
    label(panel, 320, y, 660, row.value, Size::kNormal, strong ? colour_of(item.level) : kInk);
    y += kRow;
  }
  y = 72 + 16 + static_cast<int>(rows.size()) * kRow + 10;
  if (gone) {
    label(g_content, 12, y, 1000, word("alarm_gone"), Size::kSmall, kWarn);
    y += 30;
  }
  paragraph(g_content, 12, y, 1000, word("alarm_help"), Size::kSmall, kSoft);
}

void on_open_firmware(lv_event_t*);   // the page of the equipment firmware, below

// Settings: a card with the state of the screen and the six sections, each one touch away; what is behind the PIN is opened inside the section.
struct Section {
  Page page;
  const char* name;
  const char* what;
  const char* symbol;
  std::uint32_t colour;
};
constexpr Section kSections[] = {
    {Page::kNetwork, "sec_network", "sec_network_desc", LV_SYMBOL_WIFI, kAccent},       {Page::kScreen, "sec_screen", "sec_screen_desc", LV_SYMBOL_IMAGE, kSun},
    {Page::kEquipment, "sec_equipment", "sec_equipment_desc", LV_SYMBOL_CHARGE, kOk},  {Page::kCard, "sec_card", "sec_card_desc", LV_SYMBOL_SD_CARD, 0xA78BFA},
    {Page::kUpdates, "sec_updates", "sec_updates_desc", LV_SYMBOL_DOWNLOAD, kWarn},    {Page::kSystem, "sec_system", "sec_system_desc", LV_SYMBOL_SETTINGS, kSoft},
};

// The line of the radio chip on the card of state: its version and that of the screen, in the colour of what that means.
void radio_state_line(lv_obj_t* parent, int x, int y, int w) {
  const web::Radio& radio = g_state.radio;
  if (radio.state == "none") {
    label(parent, x, y, w, "--", Size::kSmall, kSoft);
  } else if (radio.state == "not_started" || radio.state == "no_answer") {
    label(parent, x, y, w, word("radio_state_" + radio.state), Size::kSmall, kWarn);
  } else {
    const std::uint32_t colour = radio.state == "major" ? kAlarm : radio.state == "minor" ? kWarn : kOk;
    label(parent, x, y, w, (radio.coprocessor.empty() ? std::string("--") : radio.coprocessor) + " / " + (radio.host.empty() ? std::string("--") : radio.host), Size::kSmall, colour);
  }
}

void page_settings() {
  // the state: address and version, the card and the PIN, the radio chip and the language
  lv_obj_t* state = card(g_content, 12, 8, 1000, 134);
  const auto pair = [state](int x, int y, int name_w, const std::string& name) { label(state, x, y, name_w, name, Size::kSmall, kSoft); };
  pair(20, 14, 150, word("ip_address"));
  label(state, 176, 14, 320, g_state.address.empty() ? word("no_address") : g_state.address, Size::kSmall);
  pair(510, 14, 120, word("version"));
  label(state, 636, 14, 346, g_state.version, Size::kSmall);
  pair(20, 54, 150, "microSD");
  label(state, 176, 54, 320, card_line(), Size::kSmall, g_state.sd_state == 1 ? kWarn : kInk);
  pair(510, 54, 60, "PIN");
  label(state, 576, 54, 406, g_state.pin_set ? word(g_state.pin_session ? "level_ok" : "block_no_pin") : word("pin_none"), Size::kSmall, g_state.pin_set ? kInk : kWarn);
  pair(20, 94, 150, word("figure_radio"));
  radio_state_line(state, 176, 94, 320);
  pair(510, 94, 120, word("language"));
  lv_obj_set_style_text_font(label(state, 636, 94, 346, std::string(text::language_name(text::effective_language(g_state.language))), Size::kSmall), &solar_font_names_s, 0);
  // the six sections, three to a row
  for (std::size_t i = 0; i < sizeof(kSections) / sizeof(kSections[0]); ++i) {
    const Section& section = kSections[i];
    lv_obj_t* tile = card(g_content, 12 + static_cast<int>(i % 3) * 336, 154 + static_cast<int>(i / 3) * 154, 328, 146);
    lv_obj_add_flag(tile, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(tile, on_section, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<std::intptr_t>(section.page)));
    lv_obj_set_style_bg_color(tile, lv_color_hex(kPanelHigh), LV_STATE_PRESSED);
    lv_obj_t* mark = badge(tile, 14, 14, 48, section.symbol, section.colour);
    lv_obj_remove_flag(mark, LV_OBJ_FLAG_CLICKABLE);   // the touch goes to the card
    label(tile, 74, 24, 240, word(section.name), Size::kNormal, kInk);
    lv_obj_t* what = paragraph(tile, 14, 72, 300, word(section.what), Size::kSmall, kSoft);
    lv_obj_set_style_text_align(what, LV_TEXT_ALIGN_LEFT, 0);
  }
}

// ---- preparing a firmware update of a battery or an inverter from the microSD card: nothing is sent (core/fw_prepare.hpp) ----
fw::Listing g_fw_listing;
std::string g_fw_chosen;            // the file touched
fw::Phase g_fw_phase = fw::Phase::kIdle;
const char* g_fw_note = "";         // how the last record ended
int g_fw_step = -1;                 // the step of the simulation shown
std::string g_fw_folder = "/firmware";   // the folder of the card shown; a missing one falls back to the card itself

void on_open_firmware(lv_event_t*) {
  touched();
  g_fw_folder = "/firmware";
  g_fw_listing = g_actions.fw_list(g_fw_folder);
  g_fw_folder = g_fw_listing.folder;
  g_fw_chosen.clear();
  g_fw_note = "";
  g_fw_step = -1;
  g_page = Page::kFirmware;
  later();
}
void on_firmware_look(lv_event_t*) {   // the card is looked for once; the page follows when it is mounted
  touched();
  g_fw_listing = g_actions.fw_list(g_fw_folder);
  g_fw_folder = g_fw_listing.folder;
  later();
}
void go_to_folder(const std::string& folder) {
  g_fw_listing = g_actions.fw_list(folder);
  g_fw_folder = g_fw_listing.folder;
  lv_obj_scroll_to_y(g_content, 0, LV_ANIM_OFF);
}
void on_firmware_folder(lv_event_t* event) {   // into a folder of the one shown
  touched();
  const auto at = static_cast<std::size_t>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  if (at < g_fw_listing.folders.size()) go_to_folder(g_fw_folder + "/" + g_fw_listing.folders[at]);
  later();
}
void on_firmware_up(lv_event_t*) {
  touched();
  go_to_folder(fw::parent(g_fw_folder));
  later();
}
void on_firmware_back(lv_event_t*) {   // back to the microSD section that opened it
  touched();
  g_page = Page::kCard;
  later();
}
bool g_fw_installable = false;      // the file touched is an image of this screen with its signature next to it
bool g_fw_install_armed = false;    // the install was touched once: a second touch starts it
std::string g_card_note;            // how the last install from the card went, shown on the page (the export is in the microSD section)

void pick_firmware(const std::string& name) {
  g_fw_chosen = name;
  g_fw_note = "";
  g_fw_step = -1;
  g_fw_install_armed = false;
  g_card_note.clear();
  // asked before the file is read: the reading holds the card
  g_fw_installable = g_actions.card_installable && g_actions.card_installable(name);
  if (g_actions.fw_choose) g_actions.fw_choose(name);
}
void on_card_install(lv_event_t*) {
  touched();
  if (!may_set_up()) return;   // installing asks for the PIN session, as on the Updates page
  if (!g_fw_install_armed) {
    g_fw_install_armed = true;
    g_card_note = word("sdi_confirm");
  } else {
    g_fw_install_armed = false;
    const std::string error = g_actions.card_install ? g_actions.card_install(g_fw_chosen) : std::string("not_available");
    g_card_note = error.empty() ? word("sdi_started") : word("sdi_failed") + " " + reason_word(error);
  }
  later();
}
void on_firmware_file(lv_event_t* event) {
  touched();
  const auto at = static_cast<std::size_t>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  if (at < g_fw_listing.files.size()) pick_firmware(g_fw_listing.files[at].name);
  later();
}
void on_firmware_record(lv_event_t*) {
  touched();
  if (!may_set_up()) return;   // it writes on the card
  if (g_state.demo) {
    g_fw_note = "fwp_demo_record";   // nothing of the made-up readings is stored
  } else {
    const fw::Reading file = g_actions.fw_reading();
    const bool done = file.phase == fw::Phase::kDone && file.name == g_fw_chosen && g_actions.fw_record &&
                      g_actions.fw_record(fw::record_line(file, fw::inventory(g_state.snapshot, g_state.link == Link::kOnline)));
    g_fw_note = done ? "fwp_recorded" : "fwp_record_failed";
  }
  later();
}
void on_firmware_simulate(lv_event_t*) {   // only words on the glass
  touched();
  g_fw_step = (g_fw_step + 1) % 5;
  later();
}

// A wrapped text of the right column from `y` down; returns where the next one goes.
int firmware_text(int y, const std::string& text, std::uint32_t colour) {
  lv_obj_t* object = paragraph(g_content, 372, y, 636, text, Size::kSmall, colour);
  lv_obj_set_style_text_align(object, LV_TEXT_ALIGN_LEFT, 0);
  lv_obj_update_layout(object);
  return y + static_cast<int>(lv_obj_get_height(object)) + 6;
}

void page_firmware() {
  lv_obj_add_flag(g_content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(g_content, LV_DIR_VER);
  button(g_content, 12, 8, 130, 52, word("back"), kPanelHigh, on_firmware_back, 0);
  label(g_content, 156, 8, 856, word("fwp_button"), Size::kNormal);
  label(g_content, 156, 40, 856, word("fwp_nothing_sent"), Size::kSmall, kWarn);
  if (!g_actions.fw_list || !g_actions.fw_reading) return;
  if (g_fw_listing.state != 2) {
    const char* why = g_fw_listing.busy ? "sd_busy" : g_fw_listing.state == 0 ? "fwp_card_off" : "fwp_card_none";
    paragraph(g_content, 112, 180, 800, word(why), Size::kNormal, kSoft);
    // no card: it is looked for only when asked (it shares its controller with the radio)
    if (g_fw_listing.state >= 1) button(g_content, 362, 290, 300, 64, word("sd_look"), kPanelHigh, on_firmware_look, 0, Size::kSmall);
    return;
  }
  // a file explorer of the card, one folder at a time: where it is, up, its folders and then its files
  int row = 76;
  label(g_content, 12, row, 344, g_fw_folder.empty() ? std::string("/") : g_fw_folder, Size::kSmall, kSoft);
  row += 32;
  if (!g_fw_folder.empty()) {
    button(g_content, 12, row, 344, 52, std::string("< ") + word("fwp_up"), kPanelHigh, on_firmware_up, 0, Size::kSmall);
    row += 58;
  }
  for (std::size_t i = 0; i < g_fw_listing.folders.size(); ++i, row += 58)
    button(g_content, 12, row, 344, 52, "[" + g_fw_listing.folders[i] + "]", kPanelHigh, on_firmware_folder, static_cast<std::intptr_t>(i), Size::kSmall);
  for (std::size_t i = 0; i < g_fw_listing.files.size(); ++i, row += 58) {
    const std::string& name = g_fw_listing.files[i].name;
    const bool here = name == g_fw_chosen;
    button(g_content, 12, row, 344, 52, name.substr(name.find_last_of('/') + 1), here ? kAccent : kPanel, on_firmware_file, static_cast<std::intptr_t>(i), Size::kSmall, here ? kBack : kInk);
  }
  if (g_fw_listing.folders.empty() && g_fw_listing.files.empty()) {
    // a folder with nothing offered can be read again after files were added (from the web Files page or a computer)
    paragraph(g_content, 372, 76, 636, word("fwp_no_files"), Size::kNormal, kSoft);
    button(g_content, 532, 160, 300, 64, word("sd_look"), kPanelHigh, on_firmware_look, 0, Size::kSmall);
    return;
  }
  const fw::Reading file = g_actions.fw_reading();
  g_fw_phase = file.phase;
  int y = 76;
  if (g_fw_chosen.empty()) {
    firmware_text(y, word("fwp_pick"), kSoft);
    return;
  }
  y = firmware_text(y, g_fw_chosen, kInk);
  if (file.name != g_fw_chosen && file.phase != fw::Phase::kReading) {   // the web access chose another file meanwhile: this page asks for its own again
    firmware_text(y, word("fwp_pick"), kSoft);
    return;
  }
  if (file.name != g_fw_chosen || file.phase == fw::Phase::kReading) {
    firmware_text(y, word("fwp_reading"), kSoft);
    return;
  }
  if (file.phase != fw::Phase::kDone) {
    firmware_text(y, word("fwp_failed"), kAlarm);
    return;
  }
  y = firmware_text(y, word("fwp_size") + ": " + std::to_string(file.size) + " B", kInk);
  y = firmware_text(y, "SHA-256: " + file.sha256.substr(0, 32) + "\n" + (file.sha256.size() > 32 ? file.sha256.substr(32) : std::string()), kInk);
  if (g_fw_installable && g_actions.card_install && may_set_up()) {
    // an image of this screen: installed with the same checks as from GitHub (signature, board, newer version), after a second touch
    button(g_content, 372, y + 4, 636, 52, word("sdi_button"), g_fw_install_armed ? kWarn : kAccent, on_card_install, 0, Size::kSmall, kBack);
    y += 64;
    const std::string result = g_actions.card_install_result ? g_actions.card_install_result() : std::string();
    if (!g_card_note.empty()) y = firmware_text(y, g_card_note, kAccent);
    if (!result.empty() && result != "installing" && result != "done") y = firmware_text(y, word("sdi_failed") + " " + result, kAlarm);
  }
  const bool described = file.description == fw::Description::kValid;
  if (described) {
    std::string models;
    for (const std::string& model : file.manifest.models) models += (models.empty() ? "" : ", ") + model;
    y = firmware_text(y, word("fwp_description") + ": " + word(file.manifest.kind == "battery" ? "nav_batteries" : "nav_inverters") + " - " + word("version") + " " + file.manifest.version + " - " + models, kInk);
  } else {
    y = firmware_text(y, word(file.description == fw::Description::kBad ? "fwp_bad_description" : "fwp_no_description"), kWarn);
  }
  if (may_set_up()) button(g_content, 372, y + 4, 312, 52, word("fwp_record"), kPanelHigh, on_firmware_record, 0, Size::kSmall);
  else label(g_content, 372, y + 18, 312, word("block_no_pin"), Size::kSmall, kWarn);
  button(g_content, 696, y + 4, 312, 52, word("fwp_simulate"), kPanelHigh, on_firmware_simulate, 0, Size::kSmall);
  y += 64;
  if (g_fw_note[0] != '\0') y = firmware_text(y, word(g_fw_note), kAccent);
  if (g_fw_step >= 0) {
    static const char* const steps[] = {"fwp_sim_check", "fwp_sim_prepare", "fwp_sim_transfer", "fwp_sim_verify", "fwp_sim_end"};
    y = firmware_text(y, word("fwp_sim_banner") + "\n" + word(steps[g_fw_step]), kWarn);
  }
  int shown = 0;
  for (const fw::Equipment& row : fw::inventory(g_state.snapshot, g_state.link == Link::kOnline && !g_state.demo)) {
    if (described && row.kind != file.manifest.kind) continue;
    if (++shown > 24) break;
    y = firmware_text(y + 4, row.id + "   " + (row.model.empty() ? std::string("--") : row.model) + "   " + word("fwp_installed") + ": " + (row.version.empty() ? std::string("--") : row.version), kInk);
    const std::vector<fw::Check> checks = fw::compatibility(file, row);
    std::string failed, unknown;
    for (const fw::Check& check : checks) {
      if (check.result == fw::Result::kPass) continue;
      std::string& list = check.result == fw::Result::kFail ? failed : unknown;
      list += (list.empty() ? "" : ", ") + word(std::string("fwp_check_") + check.id);
    }
    std::string verdict = word(fw::prepared(checks) ? "fwp_prepared" : "fwp_not_prepared");
    if (!failed.empty()) verdict += " - " + word("fwp_fails") + ": " + failed;
    if (!unknown.empty()) verdict += " - " + word("fwp_unknown") + ": " + unknown;
    y = firmware_text(y, verdict, fw::prepared(checks) ? kOk : kWarn);
  }
  if (shown == 0) y = firmware_text(y, word("fwp_no_equipment"), kSoft);
  box(g_content, 12, y + 8, 1, 1, kBack, 0);
}

// ---- settings exported to the card taken back (core/config_import.hpp): the exports, what one would change, and a second touch that applies it as a whole ----
std::vector<std::string> g_imports;   // the folders of the exports, the newest first
std::string g_import_error;           // why they could not be listed
ImportView g_import;                  // what the file chosen would change; no folder while none is chosen
bool g_import_reading = false;        // the file is being read by another task
bool g_import_armed = false;          // the apply was touched once: a second touch applies
std::string g_import_note;            // how the last apply went
int g_import_waited = 0;

void forget_import() {
  g_import = ImportView{};
  g_import_armed = false;
  if (g_actions.import_forget) g_actions.import_forget();
}

// The card is read once each time a person asks (it shares its controller with the radio).
void read_imports() {
  g_imports.clear();
  g_import_error = g_actions.import_list ? g_actions.import_list(g_imports) : std::string("no_card");
}

void on_open_import(lv_event_t*) {
  touched();
  if (!may_set_up() || !g_actions.import_list) return;
  forget_import();
  g_import_note.clear();
  read_imports();
  g_page = Page::kImport;
  lv_obj_scroll_to_y(g_content, 0, LV_ANIM_OFF);
  later();
}
void on_import_back(lv_event_t*) {
  touched();
  forget_import();
  g_import_note.clear();
  g_page = Page::kCard;   // back to the microSD section that opened it
  later();
}
void on_import_look(lv_event_t*) {
  touched();
  if (!may_set_up() || g_import_reading) return;
  forget_import();
  g_import_note.clear();
  read_imports();
  later();
}

// The reading runs in another task (a passphrase takes many rounds): ask every 200 ms whether it has answered; give up after two minutes.
void poll_import(lv_timer_t* timer) {
  ImportView found;
  const bool done = g_actions.import_take && g_actions.import_take(found);
  if (!done && ++g_import_waited < 600) return;
  if (done) g_import = std::move(found);
  else g_import.error = "no_answer";
  g_import_reading = false;
  lv_timer_delete(timer);
  if (g_page == Page::kImport) later();
}

void begin_import(std::string folder, std::string passphrase) {
  if (!may_set_up() || !g_actions.import_begin || !g_actions.import_take || g_import_reading) return;
  forget_import();
  g_import_note.clear();
  g_import.folder = folder;
  const bool started = g_actions.import_begin(folder, passphrase);
  std::fill(passphrase.begin(), passphrase.end(), '\0');
  if (!started) {
    g_import.error = "busy";
  } else {
    g_import_reading = true;
    g_import_waited = 0;
    lv_timer_create(poll_import, 200, nullptr);
  }
  later();
}

void on_import_folder(lv_event_t* event) {
  touched();
  const auto at = static_cast<std::size_t>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  if (at < g_imports.size()) begin_import(g_imports[at], "");
}

void on_import_passphrase(lv_event_t*) {
  touched();
  if (!may_set_up() || g_import.folder.empty() || g_import_reading) return;
  forget_export();
  g_overlay = Overlay::kPassphrase;
  later();
}

// The passphrase is handed to the reading and wiped from the field: it is kept nowhere.
void on_passphrase_typed(lv_event_t* event) {
  touched();
  std::string typed;
  if (lv_event_get_code(event) == LV_EVENT_READY && g_typed != nullptr) typed = lv_textarea_get_text(g_typed);
  if (g_typed != nullptr) lv_textarea_set_text(g_typed, "");
  g_overlay = Overlay::kNone;
  if (g_export_step != 0) export_typed(typed);
  else if (!typed.empty()) begin_import(g_import.folder, typed);
  std::fill(typed.begin(), typed.end(), '\0');
  later();
}

void on_import_apply(lv_event_t*) {
  touched();
  if (!may_set_up() || !g_actions.import_apply || g_import_reading || g_import.folder.empty() || !g_import.error.empty()) return;
  if (!g_import_armed) {
    g_import_armed = true;
    g_import_note = word(g_import.restart ? "sdr_confirm_restart" : "sdr_confirm");
    later();
    return;
  }
  g_import_armed = false;
  const std::string result = g_actions.import_apply();
  if (result.empty() || result == "restart") {
    forget_import();
    g_import_note = word(result.empty() ? "sdr_applied" : "sdr_restarting");
  } else if (result == "changed") {
    g_import_note = word("sdr_err_changed");
  } else {
    g_import_note = word("sdr_failed") + " " + result;
  }
  later();
}

void draw_passphrase() {
  label(g_layer, 20, 20, 984, word(g_export_step == 0 ? "sdr_passphrase" : g_export_step == 1 ? "sdx_passphrase" : "sdx_again"), Size::kNormal, kInk);
  g_typed = lv_textarea_create(g_layer);
  lv_obj_set_pos(g_typed, 20, 70);
  lv_obj_set_size(g_typed, 880, 60);
  lv_obj_t* eye = box(g_layer, 914, 70, 90, 60, kPanelHigh);
  lv_obj_add_flag(eye, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t* icon = lv_label_create(eye);
  lv_obj_set_style_text_font(icon, &lv_font_montserrat_24, 0);
  lv_obj_set_style_text_color(icon, lv_color_hex(kInk), 0);
  lv_label_set_text(icon, LV_SYMBOL_EYE_OPEN);
  lv_obj_center(icon);
  lv_obj_add_event_cb(eye, on_reveal, LV_EVENT_CLICKED, icon);
  lv_obj_set_style_text_font(g_typed, &lv_font_montserrat_24, 0);
  lv_textarea_set_one_line(g_typed, true);
  lv_textarea_set_password_mode(g_typed, true);
  lv_textarea_set_max_length(g_typed, static_cast<std::uint32_t>(backup::kMaxPassphrase));
  lv_obj_t* keyboard = lv_keyboard_create(g_layer);
  lv_obj_set_size(keyboard, kWidth, 360);
  lv_obj_align(keyboard, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_obj_set_style_text_font(keyboard, &lv_font_montserrat_24, 0);
  lv_keyboard_set_textarea(keyboard, g_typed);
  lv_obj_add_event_cb(keyboard, [](lv_event_t*) { touched(); }, LV_EVENT_VALUE_CHANGED, nullptr);   // typing keeps the PIN session open
  lv_obj_add_event_cb(keyboard, on_passphrase_typed, LV_EVENT_READY, nullptr);
  lv_obj_add_event_cb(keyboard, on_passphrase_typed, LV_EVENT_CANCEL, nullptr);
}

// Why a file cannot be applied, in the words of the screen.
std::string import_error_text(const ImportView& view) {
  const std::string& error = view.error;
  if (error == "needs_passphrase" || error == "wrong_passphrase" || error == "invalid" || error == "unchanged") return word("sdr_err_" + error);
  if (error == "refused") return word("sdr_err_refused") + " " + view.key;
  if (error == "too_large" || error == "bad_name") return word("sdr_err_invalid");
  return word("sdr_unreadable") + " " + error;
}

// What the file leaves out, each with the value of now kept: settings this screen does not know, values it refuses, settings the file does not have.
int import_notes(int y) {
  const auto joined = [](const std::vector<std::string>& names) {
    std::string out;
    for (const std::string& name : names) out += (out.empty() ? "" : ", ") + name;
    return out;
  };
  if (!g_import.unknown.empty()) y = firmware_text(y, word("sdr_unknown") + " " + joined(g_import.unknown), kSoft);
  if (!g_import.refused.empty()) y = firmware_text(y, word("sdr_refused_values") + " " + joined(g_import.refused), kWarn);
  if (!g_import.missing.empty()) y = firmware_text(y, word("sdr_missing") + " " + joined(g_import.missing), kSoft);
  return y;
}

void page_import() {
  lv_obj_add_flag(g_content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(g_content, LV_DIR_VER);
  button(g_content, 12, 8, 130, 52, word("back"), kPanelHigh, on_import_back, 0);
  label(g_content, 156, 8, 856, word("sdr_button"), Size::kNormal);
  label(g_content, 156, 40, 856, word("sdr_never"), Size::kSmall, kSoft);
  if (!may_set_up()) {   // the PIN session ended: nothing read is shown nor applied
    label(g_content, 20, 96, 980, word("setup_locked"), Size::kNormal, kWarn);
    return;
  }
  // the exports on the left, the newest first; the card is read again only when asked
  int row = 76;
  if (!g_import_error.empty() || g_imports.empty()) {
    lv_obj_t* why = paragraph(g_content, 12, row, 344, g_import_error.empty() ? word("sdr_none") : g_import_error == "no_card" ? word("fwp_card_none") : word("sdr_unreadable") + " " + g_import_error,
                              Size::kSmall, kSoft);
    lv_obj_update_layout(why);
    row += static_cast<int>(lv_obj_get_height(why)) + 8;
  }
  for (std::size_t i = 0; i < g_imports.size(); ++i, row += 58) {
    const bool here = g_imports[i] == g_import.folder;
    button(g_content, 12, row, 344, 52, g_imports[i], here ? kAccent : kPanel, on_import_folder, static_cast<std::intptr_t>(i), Size::kSmall, here ? kBack : kInk);
  }
  button(g_content, 12, row, 344, 52, word("sd_look"), kPanelHigh, on_import_look, 0, Size::kSmall);
  // what the file chosen would change, before anything is applied
  int y = 76;
  if (g_import.folder.empty() && g_import_reading) {   // left while it was being read and came back: the reading goes on
    firmware_text(y, word("fwp_reading"), kSoft);
    return;
  }
  if (g_import.folder.empty()) {
    y = firmware_text(y, word("sdr_pick"), kSoft);
    if (!g_import_note.empty()) firmware_text(y, g_import_note, kAccent);
    return;
  }
  y = firmware_text(y, "/armor-export/" + g_import.folder, kInk);
  if (g_import_reading) {
    firmware_text(y, word("fwp_reading"), kSoft);
    return;
  }
  if (!g_import.error.empty()) {
    y = firmware_text(y, import_error_text(g_import), g_import.error == "unchanged" ? kSoft : kWarn);
    if (g_import.error == "unchanged") y = import_notes(y);
    if (g_import.error == "needs_passphrase" || g_import.error == "wrong_passphrase") {
      button(g_content, 372, y + 4, 636, 52, word("sdr_passphrase_button"), kAccent, on_import_passphrase, 0, Size::kSmall, kBack);
      y += 64;
    }
    if (!g_import_note.empty()) firmware_text(y, g_import_note, kAccent);
    return;
  }
  const auto shown = [](const std::string& value) { return value.empty() ? std::string("-") : value; };
  for (const restore::Line& line : g_import.lines) y = firmware_text(y, line.key + ": " + shown(line.before) + "  ->  " + shown(line.after), kInk);
  for (const std::string& name : g_import.secrets) y = firmware_text(y, name + ": " + word("sdr_replaced"), kWarn);
  if (g_import.orders_off) y = firmware_text(y, word("sdr_orders_off"), kWarn);
  y = import_notes(y);
  y = firmware_text(y, word(g_import.restart ? "sdr_restart_needed" : "sdr_at_once"), kSoft);
  button(g_content, 372, y + 4, 636, 52, word("sdr_apply"), g_import_armed ? kWarn : kAccent, on_import_apply, 0, Size::kSmall, kBack);
  y += 64;
  if (!g_import_note.empty()) y = firmware_text(y, g_import_note, kAccent);
  box(g_content, 12, y + 8, 1, 1, kBack, 0);
}

// The history of the orders sent from this screen: when, what, to which battery and how it ended. Behind the PIN session; it never shows a PIN nor a whole serial number.
void page_orders() {
  section_head("oh_button", "oh_help");
  if (!may_set_up() || !g_actions.order_history) {
    locked_card();
    section_end();
    return;
  }
  const std::vector<order::LogEntry> entries = g_actions.order_history();
  group_open(word("oh_button"));
  if (entries.empty()) group_text(word("oh_empty"), kSoft);
  for (const order::LogEntry& entry : entries) {
    std::string when = "--";
    if (entry.wall_s > 0) {
      const std::time_t seconds = static_cast<std::time_t>(entry.wall_s);
      char stamp[24];
      std::tm local{};
      if (localtime_r(&seconds, &local) != nullptr && std::strftime(stamp, sizeof stamp, "%Y-%m-%d %H:%M", &local) > 0) when = stamp;
    }
    const std::string key = "oh_" + entry.result;
    const bool known = entry.result == "done" || entry.result == "partial" || entry.result == "failed" || entry.result == "refused" || entry.result == "not_sent";
    const std::uint32_t colour = entry.result == "done" ? kOk : entry.result == "partial" || entry.result == "not_sent" ? kWarn : kAlarm;
    std::string line = when + "   " + word(entry.op == "fault_clear" ? "clear_faults" : "reset_counters") + "   " + entry.node + " / " + word("order_port_label") + " " + std::to_string(entry.port);
    if (!entry.serial_tail.empty()) line += " / ..." + entry.serial_tail;
    line += "   " + word(known ? key : std::string("oh_unknown"));
    if (!entry.code.empty()) line += " (" + entry.code + ")";
    group_text(line, colour);
  }
  group_close();
  section_end();
}

// The choice of the Wi-Fi network by hand (the setting wifi.prefer): a touch asks for the network the screen is not on, and it stays on it while it can be joined. With no backup
// network set there is nothing to choose: the button is dimmed and does nothing. No PIN: it only picks between two networks that are already set up.
void on_wifi_switch(lv_event_t*) {
  touched();
  if (g_actions.apply && !g_state.wifi_using.empty()) {
    const bool backup = g_state.wifi_using == "backup";
    g_actions.apply("wifi.prefer", wififallback::prefer_text(wififallback::other_choice(backup ? wififallback::Network::kBackup : wififallback::Network::kMain)));
  }
  later();
}

// The block of the left column of About: which network the screen asks for, its name and signal (the lines of the page), how it was chosen and the button for the other one.
void wifi_choice(const std::vector<std::pair<std::string, std::string>>& about) {
  const bool has_backup = !g_state.wifi_using.empty();
  const bool backup = g_state.wifi_using == "backup";
  constexpr int kTop = 200, kLeft = 12, kWide = 316;
  if (!has_backup) {
    label(g_content, kLeft, kTop, kWide, word("wifi_no_backup"), Size::kSmall, kWarn, LV_TEXT_ALIGN_CENTER);
  } else {
    label(g_content, kLeft, kTop, kWide, word(backup ? "wifi_on_backup" : "wifi_on_main"), Size::kSmall, backup ? kWarn : kSoft, LV_TEXT_ALIGN_CENTER);
    std::string network, signal;
    for (const auto& fact : about) {
      if (fact.first == "about_wifi_net") network = fact.second;
      else if (fact.first == "about_wifi_signal") signal = fact.second;
    }
    if (!network.empty()) label(g_content, kLeft, kTop + 24, kWide, signal.empty() || signal == cover::kUnknown ? network : network + "  " + signal, Size::kSmall, kInk, LV_TEXT_ALIGN_CENTER);
    label(g_content, kLeft, kTop + 48, kWide, word(g_state.wifi_prefer == "auto" ? "wifi_mode_auto" : "wifi_mode_hand"), Size::kSmall, kSoft, LV_TEXT_ALIGN_CENTER);
  }
  button(g_content, kLeft, 276, kWide, 56, word(backup ? "wifi_use_main" : "wifi_use_backup"), has_backup ? kPanelHigh : kPanel, on_wifi_switch, 0, Size::kSmall, has_backup ? kAccent : kSoft);
}

// The About page: the family, who made it, the licences and the facts that tell what image this is and whether it can be trusted.
void page_about() {
  brand::emblem(g_content, 170, 96, 240, animations_on());   // smaller than before and higher: the left column also holds the choice of the Wi-Fi network
  const std::vector<std::pair<std::string, std::string>> about = g_actions.about ? g_actions.about() : std::vector<std::pair<std::string, std::string>>{};
  wifi_choice(about);
  button(g_content, 12, 340, 316, 56, word("back"), kPanelHigh, on_about_back, 0, Size::kSmall);
  lv_obj_t* name = label(g_content, 360, 4, 640, "A.R.M.O.R.", Size::kLarge, kInk);
  lv_obj_set_style_text_letter_space(name, 6, 0);
  label(g_content, 360, 58, 640, word("splash_type"), Size::kNormal, kSun);
  label(g_content, 360, 100, 640, word("about_by") + ": JuanenRac (Electro Hobby 3D)", Size::kSmall, kInk);
  label(g_content, 360, 126, 640, "GPL-3.0-or-later", Size::kSmall, kSoft);
  lv_obj_t* third = paragraph(g_content, 360, 152, 640, word("about_third") + ": LVGL (MIT), Inter / Noto (OFL), ESP-IDF, esp_hosted (Apache-2.0)", Size::kSmall, kSoft);
  lv_obj_set_style_text_align(third, LV_TEXT_ALIGN_LEFT, 0);
  if (!g_actions.about) return;
  lv_obj_update_layout(third);
  int y = 152 + static_cast<int>(lv_obj_get_height(third)) + 12;
  label(g_content, 360, y, 640, word("about_system"), Size::kSmall, kAccent);
  y += 28;
  // more facts than fit are reached by scrolling the page
  lv_obj_add_flag(g_content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(g_content, LV_DIR_VER);
  for (const auto& fact : about) {
    label(g_content, 360, y, 190, word(fact.first), Size::kSmall, kSoft);
    label(g_content, 560, y, 450, fact.second, Size::kSmall, kInk);
    y += 26;
  }
  // the radio chip: what was last read of it, never asked here (core/radio_about.hpp)
  if (!g_actions.radio_about) return;
  y += 10;
  label(g_content, 360, y, 640, word("about_radio"), Size::kSmall, kAccent);
  y += 28;
  for (const radio::Fact& fact : g_actions.radio_about()) {
    const std::uint32_t colour = fact.value == "radio_compat_major" ? kAlarm : fact.value == "radio_state_minor" ? kWarn : fact.value == "radio_compat_ok" ? kOk : kInk;
    label(g_content, 360, y, 264, word(fact.name), Size::kSmall, kSoft);   // the names of this block are longer than those above
    lv_obj_t* value = paragraph(g_content, 632, y, 378, fact.word ? word(fact.value) : fact.value, Size::kSmall, colour);
    lv_obj_set_style_text_align(value, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_update_layout(value);
    y += std::max(26, static_cast<int>(lv_obj_get_height(value)) + 4);
  }
  box(g_content, 360, y + 8, 1, 1, kBack, 0);   // room under the last line, so that it can be scrolled clear of the navigation bar
}

void draw_order_serial() {
  const bool refused = std::string_view(g_notice) == "value_refused";
  label(g_layer, 20, 20, 984, word(refused ? "value_refused" : g_order_second ? "order_serial_again" : "order_serial"), Size::kNormal, refused ? kWarn : kInk);
  g_typed = lv_textarea_create(g_layer);
  lv_obj_set_pos(g_typed, 20, 70);
  lv_obj_set_size(g_typed, 984, 60);
  lv_obj_set_style_text_font(g_typed, &lv_font_montserrat_24, 0);
  lv_textarea_set_one_line(g_typed, true);
  lv_textarea_set_max_length(g_typed, 24);
  lv_obj_t* keyboard = lv_keyboard_create(g_layer);
  lv_obj_set_size(keyboard, kWidth, 360);
  lv_obj_align(keyboard, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_obj_set_style_text_font(keyboard, &lv_font_montserrat_24, 0);
  lv_keyboard_set_textarea(keyboard, g_typed);
  lv_obj_add_event_cb(keyboard, [](lv_event_t*) { touched(); }, LV_EVENT_VALUE_CHANGED, nullptr);
  lv_obj_add_event_cb(keyboard, on_order_serial, LV_EVENT_READY, nullptr);
  lv_obj_add_event_cb(keyboard, on_order_serial, LV_EVENT_CANCEL, nullptr);
}

void draw_order_keys() {
  const bool port = g_overlay == Overlay::kOrderPort;
  lv_obj_t* card = box(g_layer, 262, 20, 500, 560, kPanel);
  label(card, 20, 14, 460, word(port ? "order_port" : "order_account_pin"), Size::kSmall, kInk, LV_TEXT_ALIGN_CENTER);
  if (!port && g_order_port > 0 && !g_order_serial.empty())   // what the order goes to, filled in by the screen
    label(card, 20, 34, 460, word("order_port_label") + " " + std::to_string(g_order_port) + " - " + g_order_serial, Size::kSmall, kSoft, LV_TEXT_ALIGN_CENTER);
  label(card, 20, 52, 460, port ? g_digits : std::string(g_digits.size(), '*'), Size::kLarge, kAccent, LV_TEXT_ALIGN_CENTER);
  if (g_notice[0] != '\0') label(card, 20, 106, 460, word(g_notice), Size::kSmall, kAlarm, LV_TEXT_ALIGN_CENTER);
  for (int key = 1; key <= 9; ++key) button(card, 40 + ((key - 1) % 3) * 144, 136 + ((key - 1) / 3) * 86, 132, 76, std::to_string(key), kPanelHigh, on_order_key, key, Size::kNormal);
  button(card, 40, 394, 132, 76, word("clear"), kPanelHigh, on_order_key, 10, Size::kSmall);
  button(card, 184, 394, 132, 76, "0", kPanelHigh, on_order_key, 0);
  button(card, 328, 394, 132, 76, word("ok"), kAccent, on_order_key, 11, Size::kSmall, kBack);
  button(card, 40, 480, 420, 66, word("cancel"), kPanelHigh, on_order_key, 12);
}

// Where the order stands, in words that say what is known and no more.
void draw_order() {
  const order::View& now = g_state.battery_order;
  lv_obj_t* card = box(g_layer, 162, 100, 700, 400, kPanel);
  const std::string where = now.node.empty() ? std::string() : now.node + " - " + word("order_port_label") + " " + std::to_string(now.port) + (now.model.empty() ? std::string() : " - " + now.model);
  label(card, 20, 18, 660, where, Size::kSmall, kSoft, LV_TEXT_ALIGN_CENTER);
  const bool finished = now.phase == order::Phase::kFinished;
  const std::uint32_t colour = !finished ? kInk : now.result == order::Result::kDone ? kOk : now.result == order::Result::kNotSent ? kWarn : kAlarm;
  paragraph(card, 30, 70, 640, word(order::status_key(now)), Size::kNormal, colour);
  if (!now.code.empty()) label(card, 20, 250, 660, word("order_reason") + ": " + now.code, Size::kSmall, kSoft, LV_TEXT_ALIGN_CENTER);
  if (now.phase == order::Phase::kArmed) {
    button(card, 40, 300, 300, 76, word("cancel"), kPanelHigh, on_order_button, 0);
    button(card, 360, 300, 300, 76, word("order_continue"), kAlarm, on_order_button, 1);
  } else {
    const bool can_cancel = now.phase == order::Phase::kSendingArm || now.phase == order::Phase::kWaitingNode;
    button(card, 200, 300, 300, 76, word(can_cancel ? "cancel" : "back"), kPanelHigh, on_order_button, 0);
  }
}

void draw_overlay() {
  g_typed = nullptr;
  lv_obj_clean(g_layer);
  if (g_overlay == Overlay::kNone) {
    lv_obj_add_flag(g_layer, LV_OBJ_FLAG_HIDDEN);
    return;
  }
  lv_obj_remove_flag(g_layer, LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_style_bg_opa(g_layer, g_overlay == Overlay::kEdit || g_overlay == Overlay::kNetworks || g_overlay == Overlay::kOrderSerial || g_overlay == Overlay::kPassphrase ? LV_OPA_COVER : LV_OPA_80, 0);
  if (g_overlay == Overlay::kEdit) {
    draw_edit();
    return;
  }
  if (g_overlay == Overlay::kPassphrase) {
    draw_passphrase();
    return;
  }
  if (g_overlay == Overlay::kNetworks) {
    draw_networks();
    return;
  }
  if (g_overlay == Overlay::kOrderSerial) {
    draw_order_serial();
    return;
  }
  if (g_overlay == Overlay::kOrderPort || g_overlay == Overlay::kOrderPin) {
    draw_order_keys();
    return;
  }
  if (g_overlay == Overlay::kOrder) {
    draw_order();
    return;
  }
  if (g_overlay == Overlay::kPin || g_overlay == Overlay::kNewPin) {
    // the same pad for the PIN and for the first PIN, which is typed twice
    const bool made = g_overlay == Overlay::kNewPin;
    const lv_event_cb_t keys = made ? on_new_key : on_key;
    lv_obj_t* card = box(g_layer, 262, 20, 500, 560, kPanel);
    label(card, 20, 14, 460, word(!made ? "pin_title" : g_new_pin_first.empty() ? "new_pin_title" : "new_pin_again"), Size::kNormal, kInk, LV_TEXT_ALIGN_CENTER);
    // the digits are never shown, only how many there are
    label(card, 20, 52, 460, std::string(g_digits.size(), '*'), Size::kLarge, kAccent, LV_TEXT_ALIGN_CENTER);
    if (g_notice[0] != '\0') label(card, 20, 106, 460, word(g_notice), Size::kSmall, kAlarm, LV_TEXT_ALIGN_CENTER);
    else if (made) label(card, 20, 106, 460, word("new_pin_rule"), Size::kSmall, kSoft, LV_TEXT_ALIGN_CENTER);
    for (int key = 1; key <= 9; ++key) button(card, 40 + ((key - 1) % 3) * 144, 136 + ((key - 1) / 3) * 86, 132, 76, std::to_string(key), kPanelHigh, keys, key, Size::kNormal);
    button(card, 40, 394, 132, 76, word("clear"), kPanelHigh, keys, 10, Size::kSmall);
    button(card, 184, 394, 132, 76, "0", kPanelHigh, keys, 0);
    button(card, 328, 394, 132, 76, word("ok"), kAccent, keys, 11, Size::kSmall, kBack);
    button(card, 40, 480, 420, 66, word("cancel"), kPanelHigh, keys, 12);
    return;
  }
  if (g_overlay == Overlay::kSilencePin) {   // the PIN of the panel account, typed each time; the digits are never shown
    lv_obj_t* pad = box(g_layer, 262, 20, 500, 560, kPanel);
    label(pad, 20, 14, 460, word("silence_pin_title"), Size::kNormal, kInk, LV_TEXT_ALIGN_CENTER);
    label(pad, 20, 52, 460, std::string(g_digits.size(), '*'), Size::kLarge, kAccent, LV_TEXT_ALIGN_CENTER);
    for (int key = 1; key <= 9; ++key) button(pad, 40 + ((key - 1) % 3) * 144, 136 + ((key - 1) / 3) * 86, 132, 76, std::to_string(key), kPanelHigh, on_silence_key, key, Size::kNormal);
    button(pad, 40, 394, 132, 76, word("clear"), kPanelHigh, on_silence_key, 10, Size::kSmall);
    button(pad, 184, 394, 132, 76, "0", kPanelHigh, on_silence_key, 0);
    button(pad, 328, 394, 132, 76, word("ok"), kAccent, on_silence_key, 11, Size::kSmall, kBack);
    button(pad, 40, 480, 420, 66, word("cancel"), kPanelHigh, on_silence_key, 12);
    return;
  }
  lv_obj_t* card = box(g_layer, 162, 130, 700, 330, kPanel);
  if (g_overlay == Overlay::kSilenceAsk) {
    paragraph(card, 30, 60, 640, word(g_silence_want ? "silence_ask" : "unsilence_ask"), Size::kNormal, kWarn);
    label(card, 30, 160, 640, g_silence_id, Size::kSmall, kSoft, LV_TEXT_ALIGN_CENTER);
    button(card, 40, 230, 300, 76, word("no"), kPanelHigh, on_silence_answer, 0);
    button(card, 360, 230, 300, 76, word("yes"), kAccent, on_silence_answer, 1, Size::kNormal, kBack);
  } else if (g_overlay == Overlay::kAsk) {
    const bool reset = g_operation != Operation::kCheck;   // both orders write to the battery and are shown as a warning
    label(card, 20, 18, 660, word("module") + " " + std::to_string(g_module) + (g_battery < g_state.snapshot.batteries.size() ? " - " + g_state.snapshot.batteries[g_battery].device : std::string()),
          Size::kNormal, kSoft, LV_TEXT_ALIGN_CENTER);
    paragraph(card, 30, 72, 640, word(g_operation == Operation::kClearFaults ? "confirm_clear_faults" : reset ? "confirm_reset" : "confirm_check"), Size::kNormal, reset ? kWarn : kInk);
    button(card, 40, 230, 300, 76, word("no"), kPanelHigh, on_answer, 0);
    button(card, 360, 230, 300, 76, word("yes"), reset ? kAlarm : kAccent, on_answer, 1, Size::kNormal, reset ? kInk : kBack);
  } else if (std::string_view(g_notice) == "radio_warn_notice") {   // the radio chip runs another major version: the way to its update is offered at once
    paragraph(card, 30, 24, 640, text::fill(word(g_notice), g_state.radio.image), Size::kSmall, kInk);
    button(card, 40, 230, 300, 76, word("back"), kPanelHigh, on_close, 0);
    if (g_actions.radio_update) button(card, 360, 230, 300, 76, word("radio_update_button"), kAccent, on_radio_open, 0, Size::kSmall, kBack);
  } else {
    paragraph(card, 30, 90, 640, word(g_notice), Size::kNormal, kInk);
    button(card, 200, 230, 300, 76, word("back"), kPanelHigh, on_close, 0);
  }
}

// DEMO, fixed over every page while the readings are made up (the word is the same in the eight languages).
void draw_demo_badge() {
  if (g_state.demo && g_demo_badge == nullptr) {
    g_demo_badge = box(lv_layer_top(), 236, 8, 120, 40, kAlarm, 8);
    lv_obj_remove_flag(g_demo_badge, LV_OBJ_FLAG_CLICKABLE);
    label(g_demo_badge, 0, 6, 120, "DEMO", Size::kNormal, kInk, LV_TEXT_ALIGN_CENTER);
  } else if (!g_state.demo && g_demo_badge != nullptr) {
    lv_obj_delete(g_demo_badge);
    g_demo_badge = nullptr;
  }
}

// ---- the coverage icon, left of the clock ----
// Four bars of growing height; the ones the signal reaches are lit (green from two bars, amber with one or none). Beside the bars a small mark says what the bars alone cannot, so that
// nothing is told by colour alone: a cross for a radio that is not joined (grey: switched off, red: switched on but not joined) and a warning triangle for a network that is joined
// while the server does not answer. The cable is a small plug box with LAN, and it replaces the bars. Made of plain LVGL shapes; it is drawn again by itself when the figures change.
lv_obj_t* g_wifi_icon = nullptr;
cover::Cover g_wifi_drawn;
constexpr int kWifiX = 886, kWifiW = 40;

void draw_wifi_icon() {
  if (g_wifi_icon == nullptr) return;
  lv_obj_clean(g_wifi_icon);
  const cover::Cover now = g_state.cover;
  g_wifi_drawn = now;
  if (now.kind == cover::Kind::kEthernet) {
    lv_obj_t* plug = box(g_wifi_icon, 0, 7, kWifiW, 22, kOk, 5);
    lv_obj_remove_flag(plug, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t* text = lv_label_create(plug);
    lv_obj_set_style_text_font(text, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(text, lv_color_hex(kBack), 0);
    lv_label_set_text(text, "LAN");
    lv_obj_center(text);
    return;
  }
  const bool joined = now.kind == cover::Kind::kOk || now.kind == cover::Kind::kNoServer;
  const std::uint32_t lit = now.bars >= 2 ? kOk : kWarn;
  for (int i = 0; i < cover::kMostBars; ++i) {
    const int height = 8 + 6 * i;
    lv_obj_t* bar = box(g_wifi_icon, 7 + 9 * i, 32 - height, 6, height, joined && i < now.bars ? lit : kOutline, 2);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_CLICKABLE);
  }
  if (now.kind == cover::Kind::kOk) return;
  lv_obj_t* sign = lv_label_create(g_wifi_icon);
  lv_obj_set_pos(sign, 0, 2);
  lv_obj_set_style_text_font(sign, &lv_font_montserrat_14, 0);
  const bool warning = now.kind == cover::Kind::kNoServer;
  lv_obj_set_style_text_color(sign, lv_color_hex(warning ? kWarn : now.kind == cover::Kind::kDisconnected ? kAlarm : kSoft), 0);
  lv_label_set_text(sign, warning ? LV_SYMBOL_WARNING : LV_SYMBOL_CLOSE);
}

// ---- the refresh icon, left of the coverage icon ----
// A touch asks the link to try the server again now (and the radio to join again when it has no network). While it tries the arrows are blue with a small bar that runs under them; the
// result stays a few seconds as a tick (the server answered) or a cross (it did not), and the icon goes back to rest. Only this icon is drawn again, never the page.
lv_obj_t* g_refresh_icon = nullptr;
retry::Phase g_refresh_drawn = retry::Phase::kIdle;
constexpr int kRefreshX = 842, kRefreshW = 40;
void set_x(void* object, int32_t value);
void animate(void* object, lv_anim_exec_xcb_t exec, int from, int to, int milliseconds, bool forever);

void draw_refresh_icon() {
  if (g_refresh_icon == nullptr) return;
  lv_obj_clean(g_refresh_icon);
  const retry::Phase now = g_actions.refresh_state ? g_actions.refresh_state() : retry::Phase::kIdle;
  g_refresh_drawn = now;
  lv_obj_t* sign = lv_label_create(g_refresh_icon);
  lv_obj_set_pos(sign, 8, 8);
  lv_obj_set_style_text_font(sign, &lv_font_montserrat_24, 0);
  const std::uint32_t colour = now == retry::Phase::kBusy ? kAccent : now == retry::Phase::kOk ? kOk : now == retry::Phase::kFailed ? kAlarm : kSoft;
  lv_obj_set_style_text_color(sign, lv_color_hex(colour), 0);
  lv_label_set_text(sign, now == retry::Phase::kOk ? LV_SYMBOL_OK : now == retry::Phase::kFailed ? LV_SYMBOL_CLOSE : LV_SYMBOL_REFRESH);
  if (now == retry::Phase::kBusy && animations_on()) {   // a small bar runs under the arrows while it tries
    lv_obj_t* bar = box(g_refresh_icon, 4, 40, 12, 4, kAccent, 2);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    animate(bar, set_x, 4, 24, 700, true);
  }
}

void on_refresh(lv_event_t*) {
  touched();
  if (g_actions.refresh) g_actions.refresh();
  draw_refresh_icon();   // the arrows turn blue at once, without waiting for the next look
}

void on_voice(lv_event_t*) {
  touched();
  if (g_actions.voice_touch) g_actions.voice_touch();
}

bool voice_offered() { return g_state.voice_orders && g_actions.voice_touch && g_actions.voice_config; }

void draw_header() {
  draw_demo_badge();
  g_wifi_icon = nullptr;   // cleaned away with the rest of the header
  g_refresh_icon = nullptr;
  lv_obj_clean(g_header);
  label(g_header, 16, 14, 208, "A.R.M.O.R. Solar", Size::kNormal, kAccent);
  if (g_state.board_battery.present) {   // the battery of the screen: an estimate from its voltage
    const Reading charge = static_cast<double>(g_state.board_battery.percent);
    const std::uint32_t colour = g_state.board_battery.low ? kWarn : kOk;
    lv_obj_t* icon = lv_label_create(g_header);
    lv_obj_set_pos(icon, 224, 16);
    lv_obj_set_style_text_font(icon, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(icon, lv_color_hex(colour), 0);
    lv_label_set_text(icon, battery_symbol(charge));
    label(g_header, 254, 17, 56, std::to_string(g_state.board_battery.percent) + "%", Size::kSmall, colour);   // wide enough for "100%"
  }
  const bool online = g_state.link == Link::kOnline;
  // with the refresh icon the state of the link moves 44 pixels to the left, and the banner of old data gets that much narrower, so that nothing overlaps the coverage icon or the time
  const bool refresh = g_actions.refresh && g_state.refresh_ok && !g_state.demo;
  const int shift = refresh ? 44 : 0;
  const int mic = voice_offered() ? 60 : 0;   // the spoken order button sits left of the state of the link, and the banner gets that much narrower
  if (g_state.link == Link::kStale) {
    lv_obj_t* banner = box(g_header, g_state.demo ? 366 : 310, 10, (g_state.demo ? 316 : 360 - shift) - mic, 36, kWarn, 8);
    label(banner, 8, 6, (g_state.demo ? 300 : 344 - shift) - mic, word("old_data"), Size::kSmall, kBack, LV_TEXT_ALIGN_CENTER);
  }
  if (mic > 0) {
    const bool on = g_state.voice.stage == voice::Stage::kRecording;
    lv_obj_t* key = box(g_header, 690 - shift - mic, 4, 52, 48, on ? kAlarm : kPanelHigh, 10);
    lv_obj_add_flag(key, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(key, on_voice, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* sign = lv_label_create(key);
    lv_obj_set_style_text_font(sign, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(sign, lv_color_hex(on ? kInk : kAccent), 0);
    lv_label_set_text(sign, on ? LV_SYMBOL_STOP : LV_SYMBOL_AUDIO);
    lv_obj_center(sign);
  }
  const Level level = online ? Level::kOk : Level::kWarn;
  mark(g_header, 690 - shift, 16, 30, level, false);
  label(g_header, 722 - shift, 17, 160, word(g_state.demo ? "link_demo" : online ? "link_online" : g_state.link == Link::kStale ? "link_stale" : "link_never"), Size::kSmall, colour_of(level));
  if (refresh) {
    g_refresh_icon = box(g_header, kRefreshX, 4, kRefreshW, 48, kBack, 0);
    lv_obj_add_flag(g_refresh_icon, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(g_refresh_icon, on_refresh, LV_EVENT_CLICKED, nullptr);
    draw_refresh_icon();
  }
  // the coverage icon sits between the state of the link and the time; a touch on it opens the figures of the Wi-Fi link (About)
  g_wifi_icon = box(g_header, kWifiX, 10, kWifiW, 36, kBack, 0);
  lv_obj_add_flag(g_wifi_icon, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(g_wifi_icon, 4);
  lv_obj_add_event_cb(g_wifi_icon, on_open_wifi, LV_EVENT_CLICKED, nullptr);
  draw_wifi_icon();
  g_clock = label(g_header, 932, 12, 80, g_actions.clock ? g_actions.clock() : std::string(), Size::kNormal, kInk, LV_TEXT_ALIGN_RIGHT);
  // a touch on the time opens the clock view
  lv_obj_add_flag(g_clock, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(g_clock, 8);
  lv_obj_add_event_cb(g_clock, on_open_clock, LV_EVENT_CLICKED, nullptr);
}

void draw_nav() {
  lv_obj_clean(g_nav);
  static const char* const keys[] = {"nav_summary", "nav_batteries", "nav_inverters", "nav_alarms", "nav_settings"};
  static const Page pages[] = {Page::kSummary, Page::kBatteries, Page::kInverters, Page::kAlarms, Page::kSettings};
  const std::vector<AlarmItem> alarms = alarms_of(g_state.snapshot, g_state.limits);
  for (int i = 0; i < 5; ++i) {
    const bool here = g_page == pages[i] || (g_page == Page::kAlarmDetail && pages[i] == Page::kAlarms) || ((g_page == Page::kCells || g_page == Page::kDetail || g_page == Page::kCellCharts || (g_page == Page::kHistory && !g_history_inverter)) && pages[i] == Page::kBatteries) || ((g_page == Page::kInverterDetail || (g_page == Page::kHistory && g_history_inverter)) && pages[i] == Page::kInverters) || (in_settings(g_page) && pages[i] == Page::kSettings) || ((g_page == Page::kFlow || g_page == Page::kClock || g_page == Page::kEnergy || g_page == Page::kTopology) && pages[i] == Page::kSummary);
    static const char* const symbols[] = {LV_SYMBOL_HOME, LV_SYMBOL_BATTERY_FULL, LV_SYMBOL_CHARGE, LV_SYMBOL_BELL, LV_SYMBOL_SETTINGS};
    lv_obj_t* tab = button(g_nav, 8 + i * 203, 6, 196, 64, "", here ? kAccent : kPanel, on_nav, static_cast<std::intptr_t>(pages[i]), Size::kSmall, here ? kBack : kInk);
    lv_obj_set_style_border_width(tab, here ? 0 : 1, 0);
    lv_obj_set_style_border_color(tab, lv_color_hex(kOutline), 0);
    lv_obj_t* icon = lv_label_create(tab);
    lv_obj_set_pos(icon, 0, 4);
    lv_obj_set_width(icon, 196);
    lv_obj_set_style_text_align(icon, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(icon, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(icon, lv_color_hex(here ? kBack : kSoft), 0);
    lv_label_set_text(icon, symbols[i]);
    label(tab, 0, 36, 196, word(keys[i]), Size::kSmall, here ? kBack : kInk, LV_TEXT_ALIGN_CENTER);
    if (pages[i] == Page::kAlarms && !alarms.empty()) mark(tab, 6, 4, 30, alarms.front().level, false);
  }
}

void rebuild() {
  if (g_content == nullptr) return;
  g_blinking.clear();
  g_lists.clear();   // the lists go with the page
  lv_obj_set_style_bg_color(lv_screen_active(), lv_color_hex(kBack), 0);
  // a page drawn again with new readings stays where the person had scrolled it; another page starts at the top
  static Page last_page = Page::kSummary;
  static std::size_t last_battery = 0;
  static int last_module = 0;
  const bool same_page = g_page == last_page && g_battery == last_battery && g_module == last_module;
  const int keep_scroll = same_page && g_overlay == Overlay::kNone ? static_cast<int>(lv_obj_get_scroll_y(g_content)) : 0;
  last_page = g_page;
  last_battery = g_battery;
  last_module = g_module;
  motion::enable(animations_on());
  motion::reset();   // what moved belongs to the page that goes
  draw_header();
  lv_obj_clean(g_content);
  g_chart_object = g_cursor_mark = g_cursor_label = nullptr;   // the objects of the charts page went with the page
  lv_obj_scroll_to_y(g_content, 0, LV_ANIM_OFF);
  lv_obj_remove_flag(g_content, LV_OBJ_FLAG_SCROLLABLE);
  switch (g_page) {
    case Page::kSummary: page_summary(); break;
    case Page::kBatteries: page_batteries(); break;
    case Page::kCells: page_cells(); break;
    case Page::kInverters: page_inverters(); break;
    case Page::kAlarms: page_alarms(); break;
    case Page::kSettings: page_settings(); break;
    case Page::kNetwork: page_network(); break;
    case Page::kScreen: page_screen(); break;
    case Page::kEquipment: page_equipment(); break;
    case Page::kCard: page_card(); break;
    case Page::kUpdates: page_updates(); break;
    case Page::kSystem: page_system(); break;
    case Page::kAbout: page_about(); break;
    case Page::kOrders: page_orders(); break;
    case Page::kHistory: page_history(); break;
    case Page::kCellCharts: page_cell_charts(); break;
    case Page::kEnergy: page_energy(); break;
    case Page::kTopology: page_topology(); break;
    case Page::kAlarmDetail: page_alarm_detail(); break;
    case Page::kDetail: page_detail(); break;
    case Page::kInverterDetail: page_inverter_detail(); break;
    case Page::kFlow: page_flow(); break;
    case Page::kClock: page_clock(); break;
    case Page::kFirmware: page_firmware(); break;
    case Page::kFiles: page_files(); break;
    case Page::kImport: page_import(); break;
  }
  // another page comes in softly; the same page drawn again with new readings does not
  if (!same_page && animations_on()) lv_obj_fade_in(g_content, 160, 0);
  const int scroll_to = g_jump_to >= 0 ? g_jump_y : keep_scroll;   // the equipment touched in the summary, or back where the person had scrolled it
  g_jump_to = -1;
  g_jump_y = 0;
  if (scroll_to > 0) {
    lv_obj_update_layout(g_content);
    lv_obj_scroll_to_y(g_content, scroll_to, LV_ANIM_OFF);
  }
  if (g_not_saved) {   // a switch or a list that did not stick says why; a touch takes the note away
    lv_obj_t* note = button(g_content, 0, 0, 760, 52, word("not_saved"), kPanelHigh, on_not_saved_seen, 0, Size::kSmall, kWarn);
    lv_obj_add_flag(note, LV_OBJ_FLAG_FLOATING);
    lv_obj_align(note, LV_ALIGN_BOTTOM_MID, 0, -4);
  }
  draw_nav();
  draw_overlay();
}

std::string signature(const State& state) {
  return std::to_string(state.board_battery.present ? state.board_battery.percent : -1) + std::to_string(state.board_battery.low) + '|' + std::to_string(state.voice_orders) + std::to_string(state.view_bank) +
         std::to_string(state.view_topology) + std::to_string(state.alert_silence) + std::to_string(static_cast<int>(state.silence.stage)) + std::to_string(state.voice.stage == voice::Stage::kRecording) + '|' + state.language + '|' + state.address + '|' + std::to_string(static_cast<int>(state.link)) + std::to_string(state.server_allows) + std::to_string(state.account_may) + std::to_string(state.account_no_pin) + std::to_string(state.orders_on) + '|' + std::to_string(state.battery_order.revision) + '|' +
         std::to_string(state.pin_set) + std::to_string(state.pin_session) + '|' + std::to_string(state.pin_locked_s > 0) + std::to_string(state.configured) + std::to_string(state.sd_state) + '|' +
         state.radio.state + state.radio.update + std::to_string(state.radio.sent / 65536) + std::to_string(state.radio.offer) + state.radio.card + state.radio.image + (state.demo_radio ? state.demo_radio->state : std::string());
}

// ---- the start-up picture ----
lv_obj_t* g_splash = nullptr;

void set_opacity(void* object, int32_t value) { lv_obj_set_style_opa(static_cast<lv_obj_t*>(object), static_cast<lv_opa_t>(value), 0); }
void set_width(void* object, int32_t value) { lv_obj_set_width(static_cast<lv_obj_t*>(object), value); }
void set_x(void* object, int32_t value) { lv_obj_set_x(static_cast<lv_obj_t*>(object), value); }

void animate(void* object, lv_anim_exec_xcb_t exec, int from, int to, int milliseconds, bool forever) {
  lv_anim_t animation;
  lv_anim_init(&animation);
  lv_anim_set_var(&animation, object);
  lv_anim_set_exec_cb(&animation, exec);
  lv_anim_set_values(&animation, from, to);
  lv_anim_set_duration(&animation, static_cast<uint32_t>(milliseconds));
  if (forever) lv_anim_set_repeat_count(&animation, LV_ANIM_REPEAT_INFINITE);
  lv_anim_set_path_cb(&animation, forever ? lv_anim_path_linear : lv_anim_path_ease_out);
  lv_anim_start(&animation);
}

void close_splash() {
  if (g_splash == nullptr) return;
  lv_obj_delete(g_splash);
  g_splash = nullptr;
}

// ---- the picture goes dark after a time without a touch ----
// The backlight of the setting screen.brightness, and what was last given to the board.
int brightness() {
  const int percent = g_actions.value ? std::atoi(g_actions.value("screen.brightness").c_str()) : 0;
  return percent >= 10 && percent <= 100 ? percent : 80;
}
int g_backlight = 80;
bool g_dark = false;
lv_obj_t* g_shield = nullptr;

// The first touch only wakes the screen: the shield takes it, so that nothing underneath is pressed by mistake.
void wake() {
  if (g_shield != nullptr) {
    lv_obj_delete(g_shield);
    g_shield = nullptr;
  }
  g_dark = false;
  motion::pause(false);
  if (g_actions.backlight) g_actions.backlight(g_backlight = brightness());
}

// ---- an update under way ----
// Over every page while an image is being installed: the phase and a bar. It is drawn by the screen's own task from what the install says it has done, and it takes every touch, so that
// nothing else is started meanwhile.
constexpr int kBarWidth = 800;
lv_obj_t* g_cover = nullptr;
lv_obj_t* g_cover_phase = nullptr;
lv_obj_t* g_cover_figure = nullptr;
lv_obj_t* g_cover_fill = nullptr;
bool g_cover_moving = false;
bool g_cover_failed = false;   // the cover now says why the install failed and waits for its button

void close_cover() {
  if (g_cover != nullptr) lv_obj_delete(g_cover);
  g_cover = nullptr;
  g_cover_failed = false;
}

bool updating() {
  return g_state.update_progress_now.stalled || g_state.update_state == "installing" || g_state.update_state == "restarting" || g_state.update_progress_now.phase != update_progress::Phase::kIdle;
}

void update_cover() {
  if (!updating()) {
    if (g_cover == nullptr) return;
    if (g_state.update_state.rfind("failed:", 0) != 0) {
      close_cover();
      return;
    }
    if (g_cover_failed) return;
    // the reason stays over the page, whatever page it is and whether or not the PIN session is still open
    g_cover_failed = true;
    lv_obj_clean(g_cover);
    g_cover_moving = false;
    paragraph(g_cover, 112, 200, kBarWidth, word("update_failed") + " " + reason_word(g_state.update_state.substr(7)), Size::kNormal, kWarn);
    button(g_cover, 354, 340, 316, 64, word("back"), kPanelHigh, [](lv_event_t*) { lv_async_call([](void*) { close_cover(); }, nullptr); }, 0);
    return;
  }
  if (g_cover_failed) close_cover();   // another try
  if (g_dark) wake();
  if (g_cover == nullptr) {
    g_cover = box(lv_layer_top(), 0, 0, kWidth, kHeight, kBack, 0);
    lv_obj_add_flag(g_cover, LV_OBJ_FLAG_CLICKABLE);
    paragraph(g_cover, 112, 160, kBarWidth, word("update_installing"), Size::kNormal, kInk);
    g_cover_phase = label(g_cover, 112, 264, 560, "", Size::kNormal, kAccent);
    g_cover_figure = label(g_cover, 672, 264, 240, "", Size::kNormal, kInk, LV_TEXT_ALIGN_RIGHT);
    lv_obj_t* track = box(g_cover, 112, 316, kBarWidth, 28, kPanelHigh, 14);
    g_cover_fill = box(track, 0, 0, 0, 28, kAccent, 14);
    g_cover_moving = false;
  }
  const update_progress::Progress& progress = g_state.update_progress_now;
  if (progress.stalled) {   // the reason, until the screen restarts
    lv_label_set_text(g_cover_phase, "");
    lv_label_set_text(g_cover_figure, "");
    if (g_cover_moving) lv_anim_delete(g_cover_fill, set_x);
    g_cover_moving = false;
    lv_obj_set_width(g_cover_fill, 0);
    if (lv_obj_get_user_data(g_cover) == nullptr) {
      paragraph(g_cover, 112, 372, kBarWidth, word("update_stalled"), Size::kNormal, kWarn);
      lv_obj_set_user_data(g_cover, g_cover);
    }
    return;
  }
  const char* phase = g_state.update_state == "restarting" ? "update_restarting"
                      : progress.phase == update_progress::Phase::kVerify ? "update_verify"
                      : progress.phase == update_progress::Phase::kDownload ? "update_download"
                                                                           : "";
  const std::string said = *phase != '\0' ? word(phase) : std::string();
  lv_label_set_text(g_cover_phase, said.c_str());
  lv_label_set_text(g_cover_figure, update_progress::figure(progress).c_str());
  const int width = update_progress::filled(progress, kBarWidth);
  if (width >= 0) {
    if (g_cover_moving) lv_anim_delete(g_cover_fill, set_x);
    g_cover_moving = false;
    lv_obj_set_x(g_cover_fill, 0);
    lv_obj_set_width(g_cover_fill, width);
  } else if (!g_cover_moving) {   // nothing to measure: a piece of the bar goes from end to end
    g_cover_moving = true;
    lv_obj_set_width(g_cover_fill, kBarWidth / 5);
    animate(g_cover_fill, set_x, 0, kBarWidth - kBarWidth / 5, 1400, true);
  }
}

void power_tick() {
  if (!g_actions.backlight || !g_actions.value) return;
  if (!g_dark && brightness() != g_backlight) g_actions.backlight(g_backlight = brightness());   // changed at the screen or on the web
  unsigned seconds = 0;
  for (const char c : g_actions.value("screen.off"))
    if (c >= '0' && c <= '9') seconds = seconds * 10 + static_cast<unsigned>(c - '0');
  const std::uint32_t idle = lv_display_get_inactive_time(nullptr);
  if (!g_dark && seconds > 0 && g_splash == nullptr && !updating() && idle >= seconds * 1000u) {
    g_dark = true;
    motion::pause(true);
    g_actions.backlight(0);
    g_shield = box(lv_layer_top(), 0, 0, kWidth, kHeight, 0x000000, 0);
    lv_obj_add_flag(g_shield, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(g_shield, [](lv_event_t*) { wake(); }, LV_EVENT_PRESSED, nullptr);
  } else if (g_dark && seconds == 0) {
    wake();
  }
}

// A finger is on the glass or a list is still sliding: drawing the page again now would stop it.
bool person_is_scrolling() {
  for (lv_indev_t* indev = lv_indev_get_next(nullptr); indev != nullptr; indev = lv_indev_get_next(indev))
    if (lv_indev_get_state(indev) == LV_INDEV_STATE_PRESSED || lv_indev_get_scroll_obj(indev) != nullptr) return true;
  return false;
}

// ---- spoken orders (core/voice_orders.hpp): what the server wrote down is matched against the closed list; an order only shows a page or stops the sound ----
voice::Config g_voice_config;
bool g_voice_config_read = false;
voice::Repeater g_repeater;
std::uint32_t g_voice_seen = 0;
lv_obj_t* g_toast = nullptr;
std::uint32_t g_toast_ms = 0, g_toast_for = 0;   // for 0: it stays until something else is said

const voice::Config& voice_config() {
  if (!g_voice_config_read && g_actions.voice_config) {
    g_voice_config_read = true;
    voice::read_config(g_actions.voice_config(), g_voice_config);
  }
  return g_voice_config;
}

void hide_toast() {
  if (g_toast != nullptr) lv_obj_delete(g_toast);
  g_toast = nullptr;
}

void toast(const std::string& text, std::uint32_t for_ms) {
  hide_toast();
  g_toast = box(lv_layer_top(), 212, kHeader + kContent - 56, 600, 48, kPanelHigh, 24);
  lv_obj_remove_flag(g_toast, LV_OBJ_FLAG_CLICKABLE);
  label(g_toast, 16, 12, 568, text, Size::kSmall, kInk, LV_TEXT_ALIGN_CENTER);
  g_toast_ms = lv_tick_get();
  g_toast_for = for_ms;
}

Page page_behind(Page page) {
  if (in_settings(page) && page != Page::kSettings) return Page::kSettings;
  if (page == Page::kCells || page == Page::kDetail || page == Page::kCellCharts || (page == Page::kHistory && !g_history_inverter)) return Page::kBatteries;
  if (page == Page::kInverterDetail || page == Page::kHistory) return Page::kInverters;
  if (page == Page::kAlarmDetail) return Page::kAlarms;
  if (page == Page::kEnergy || page == Page::kTopology) return Page::kFlow;
  return Page::kSummary;
}

void say_alarms() {
  bool battery = false, inverter = false;
  for (const AlarmItem& alarm : alarms_of(g_state.snapshot, g_state.limits))
    if (alarm.level >= Level::kAlarm) (alarm.module > 0 || alarm.cell > 0 ? battery : inverter) = true;
  if (!g_actions.sound) return;
  if (battery) g_actions.sound(sound::Event::kBatteryAlarm);
  if (inverter) g_actions.sound(sound::Event::kInverterAlarm);
}

void run_order_said(const voice::Command& command) {
  const auto [verb, target] = voice::action_parts(command.action);
  if (verb == "back") {
    g_page = page_behind(g_page);
  } else if (verb == "speak" && target == "stop") {
    g_repeater.silence(voice_config().settings);
    if (g_actions.sound_stop) g_actions.sound_stop();
  } else if (verb == "speak") {
    g_page = Page::kAlarms;
    say_alarms();
  } else if (target == "Summary") {
    g_page = Page::kSummary;
  } else if (target == "Batteries") {
    g_page = Page::kBatteries;
  } else if (target == "Inverters") {
    g_page = Page::kInverters;
  } else if (target == "Alarms") {
    g_page = Page::kAlarms;
  } else if (target == "Flow") {
    g_page = Page::kFlow;
  } else if (target == "Energy" && g_actions.energy_take) {
    g_page = Page::kEnergy;
    ask_energy_now();
  } else if (target == "History" && g_actions.history_take && !g_state.snapshot.batteries.empty()) {
    g_history_inverter = false;
    g_history_bank = g_state.view_bank;
    if (static_cast<std::size_t>(g_chart) >= kChartCount) g_chart = ChartId::kVoltage;
    if (g_battery >= g_state.snapshot.batteries.size()) g_battery = 0;
    g_page = Page::kHistory;
    g_zoom = ZoomState{};
    g_cursor_fraction = -1;
    ask_history_now();
  }
  later();
}

void voice_tick() {
  if (g_toast != nullptr && g_toast_for > 0 && lv_tick_elaps(g_toast_ms) >= g_toast_for) {
    hide_toast();
    if (g_actions.voice_dismiss) g_actions.voice_dismiss();
  }
  const voice::Turn& turn = g_state.voice;
  if (turn.generation == g_voice_seen) return;
  g_voice_seen = turn.generation;
  if (!voice_offered() || turn.stage == voice::Stage::kIdle) return;
  if (turn.stage == voice::Stage::kDone) {
    const voice::Command* command = voice::match(voice_config(), text::effective_language(g_state.language), turn.heard);
    // an order waits for nothing and asks for nothing: it is not taken while a question or a pad is on the screen
    if (command == nullptr || g_overlay != Overlay::kNone || service_ui::is_open()) {
      toast(word("voice_unknown"), 5000);
    } else {
      toast(turn.heard, 3000);
      run_order_said(*command);
    }
    return;
  }
  const bool busy = turn.stage == voice::Stage::kRecording || turn.stage == voice::Stage::kSending;
  toast(word(voice::status_key(turn.stage)), busy ? 0u : 5000u);
}

// The sounds: once when an alarm, a question of the service mode, a cut in the chain or a low battery begins.
sound::Watch g_sounds;
void sound_tick() {
  if (!g_actions.sound) return;
  sound::Now now;
  for (const AlarmItem& alarm : alarms_of(g_state.snapshot, g_state.limits)) {
    if (alarm.level < Level::kAlarm) continue;
    ++now.alarms;
    const bool of_battery = alarm.module > 0 || alarm.cell > 0;   // a module or a cell is a battery; anything else is the equipment around it
    (of_battery ? now.battery_alarms : now.inverter_alarms) += 1;
    (of_battery ? now.battery_keys : now.other_keys).insert(alarm.equipment + "|" + std::to_string(alarm.module) + "|" + std::to_string(alarm.cell) + "|" + alarm.code);
  }
  for (const service::Session& session : service_ui::machine().sessions()) {
    now.question = now.question || session.question != service::Question::kNone;
    if (service_ui::is_open())
      for (const service::Warning warning : session.warnings) now.chain_cut = now.chain_cut || warning == service::Warning::kChainCut;
  }
  now.battery_low = g_state.board_battery.low;
  for (const sound::Event event : g_sounds.look(now)) g_actions.sound(event);
  // a spoken alarm said again while it lasts (sound.repeat): the first time is the one of the watch above
  if (!g_state.spoken_repeat) return;
  static bool said_once = false;
  const bool active = now.alarms > 0;
  if (!active) said_once = false;
  if (g_repeater.due(active, static_cast<std::int64_t>(lv_tick_get()), voice_config().settings)) {
    if (said_once) g_actions.sound(now.battery_alarms > 0 ? sound::Event::kBatteryAlarm : sound::Event::kInverterAlarm);
    said_once = true;
  }
}

// The microphone test of the Screen section: the bar follows the level while the section is shown.

void mic_tick() {
  if (g_page != Page::kScreen) g_mic_test = false;
  if (!g_mic_test || g_mic_bar == nullptr || !g_actions.microphone) return;
  const int level = g_actions.microphone();
  lv_bar_set_value(g_mic_bar, level < 0 ? 0 : level, LV_ANIM_OFF);
  if (g_mic_text != nullptr) lv_label_set_text(g_mic_text, level < 0 ? "--" : (std::to_string(level) + " %").c_str());
}

void on_sound_test(lv_event_t*) {
  touched();
  if (g_actions.sound) g_actions.sound(sound::Event::kQuestion);
}

void on_mic_test(lv_event_t*) {
  touched();
  g_mic_test = !g_mic_test;
  later();
}

void tick(lv_timer_t*) {
  if (!g_source) return;
  take_state();
  g_alarm_clock.see(alarms_of(g_state.snapshot, g_state.limits), lv_tick_get(), static_cast<std::uint32_t>(g_state.alarm_forget_s) * 1000u);
  sound_tick();
  voice_tick();
  mic_tick();
  // the radio chip runs another major version: said once after the start (also by the demonstration), with the way to its update
  if (!g_radio_warned && g_overlay == Overlay::kNone && g_splash == nullptr) {
    const bool made_up = g_state.demo_radio && radio::should_warn(g_state.demo_radio->state);
    if (radio::should_warn(g_state.radio.state) || made_up) {
      g_radio_warned = true;
      g_notice = "radio_warn_notice";
      g_overlay = Overlay::kNotice;
      g_drawn_signature.clear();
    }
  }
  update_cover();
  power_tick();
  if (g_clock != nullptr && g_actions.clock) {   // the minute moves on without anything else changing
    const std::string time = g_actions.clock();
    if (time != lv_label_get_text(g_clock)) {
      lv_label_set_text(g_clock, time.c_str());
      if (g_page == Page::kClock) later();
    }
  }
  if (g_wifi_icon != nullptr && g_state.cover != g_wifi_drawn) draw_wifi_icon();   // the bars follow the signal without drawing the page again
  if (g_refresh_icon != nullptr && g_actions.refresh_state && g_actions.refresh_state() != g_refresh_drawn) draw_refresh_icon();   // so does the refresh icon: busy, result, rest
  const std::string now = signature(g_state);
  // the page of charts keeps reading the history while it is open, and is drawn again when a new reading or a failure arrives
  if (g_page == Page::kHistory) {
    if (take_history()) g_history_dirty = true;   // kept until the page is drawn: a finger on the screen delays the drawing, not the news
    if (lv_tick_elaps(g_history_asked_ms) >= kPollHistoryMs) ask_history_now();
  }
  // so does the page of the cell charts, for the cells of its battery
  if (g_page == Page::kCellCharts) {
    if (take_cells()) g_history_dirty = true;
    if (lv_tick_elaps(g_cells_asked_ms) >= kPollHistoryMs) ask_cells_now();
  }
  // and the energy page, for the view it shows
  if (g_page == Page::kTopology) {
    if (take_topology()) g_history_dirty = true;
    if (lv_tick_elaps(g_topology_asked_ms) >= kPollHistoryMs) ask_topology_now();
  }
  if (g_page == Page::kEnergy) {
    if (take_energy()) g_history_dirty = true;
    if (lv_tick_elaps(g_energy_asked_ms) >= kPollHistoryMs) ask_energy_now();
  }
  // the firmware page follows the card and the reading of the file
  if (g_page == Page::kFirmware && g_actions.fw_list && g_actions.fw_reading) {
    const fw::Phase phase = g_actions.fw_reading().phase;
    if ((g_fw_listing.state == 2) != (g_state.sd_state == 2) && phase != fw::Phase::kReading) {
      g_fw_listing = g_actions.fw_list(g_fw_folder);
      g_history_dirty = true;
    }
    if (phase != g_fw_phase) g_history_dirty = true;
  }
  // the page is drawn again only when something changed, so that a finger on a button does not lose it
  if (person_is_scrolling()) return;   // the new readings are drawn as soon as the finger is up
  if (list_open() && may_set_up()) return;   // an open list is not drawn over; it goes when the PIN session ends
  if (g_overlay == Overlay::kEdit && may_set_up()) return;   // what is being typed is not drawn over
  if (g_overlay == Overlay::kPassphrase && may_set_up()) return;
  if (g_export_step != 0 && !may_set_up()) {   // the PIN session ended: what was typed is forgotten
    forget_export();
    if (g_overlay == Overlay::kPassphrase) g_overlay = Overlay::kNone;
    g_drawn_signature.clear();
  }
  if (g_page == Page::kImport && !may_set_up() && (!g_import.folder.empty() || g_overlay == Overlay::kPassphrase)) {   // the PIN session ended: what was read is forgotten
    forget_import();
    if (g_overlay == Overlay::kPassphrase) g_overlay = Overlay::kNone;
    g_drawn_signature.clear();
  }
  const bool typing_order = g_overlay == Overlay::kOrderPort || g_overlay == Overlay::kOrderSerial || g_overlay == Overlay::kOrderPin;
  if (typing_order && !g_state.pin_session) {   // the session of the screen ended: what was typed is forgotten (an armed order expires by itself)
    forget_typed();
    g_overlay = Overlay::kNone;
    g_drawn_signature.clear();
  } else if (g_overlay == Overlay::kOrderSerial) {
    return;
  }
  if ((g_overlay == Overlay::kSilenceAsk || g_overlay == Overlay::kSilencePin) && !may_silence()) {   // the switch or the link went: nothing is left typed
    order::wipe(g_digits);
    g_overlay = Overlay::kNone;
    g_drawn_signature.clear();
  }
  if (g_page == Page::kSystem && now == g_drawn_signature && g_overlay == Overlay::kNone) return;   // its figures and log are read at leisure; opening it again reads them again
  if (now != g_drawn_signature || g_state.generation != g_drawn_generation || g_history_dirty) {
    g_history_dirty = false;
    if (g_overlay == Overlay::kEdit) g_overlay = Overlay::kNone;
    if (!g_state.pin_session && g_overlay == Overlay::kAsk) g_overlay = Overlay::kNone;   // the session ended while the question was open
    g_drawn_signature = now;
    g_drawn_generation = g_state.generation;
    rebuild();
  }
}

void blink(lv_timer_t*) {
  const bool on = lit(Level::kAlarm, static_cast<std::int64_t>(lv_tick_get()));
  const lv_opa_t shown = static_cast<lv_opa_t>(animations_on() ? flow::pulse(lv_tick_get()) : on ? 255 : 51);   // 51: a fifth
  for (lv_obj_t* object : g_blinking) lv_obj_set_style_opa(object, shown, 0);
}

}  // namespace

void splash(int milliseconds) {
  if (g_splash != nullptr || lv_screen_active() == nullptr) return;
  const bool moving = animations_on();
  g_splash = box(lv_layer_top(), 0, 0, kWidth, kHeight, brand::kInk, 0);
  lv_obj_add_flag(g_splash, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(g_splash, [](lv_event_t*) { close_splash(); }, LV_EVENT_CLICKED, nullptr);   // a touch skips it
  brand::backdrop(g_splash, kWidth, kHeight);
  brand::emblem(g_splash, kWidth / 2, 214, 448, moving);
  // the name of the family in the Latin letters of every language
  lv_obj_t* name = label(g_splash, 0, 400, kWidth, "A.R.M.O.R.", Size::kLarge, kInk, LV_TEXT_ALIGN_CENTER);
  lv_obj_set_style_text_font(name, &solar_font_latin_l, 0);
  lv_obj_set_height(name, lv_font_get_line_height(&solar_font_latin_l));
  lv_obj_set_style_text_letter_space(name, 14, 0);
  lv_obj_t* type = label(g_splash, 0, 464, kWidth, word("splash_type"), Size::kNormal, brand::kSun, LV_TEXT_ALIGN_CENTER);
  lv_obj_set_style_text_letter_space(type, 4, 0);
  lv_obj_t* line = box(g_splash, kWidth / 2 - (moving ? 0 : 120), 510, moving ? 0 : 240, 3, brand::kGreen, 1);   // it grows from the middle
  if (moving) {
    animate(line, set_width, 0, 240, 900, false);
    animate(line, set_x, kWidth / 2, kWidth / 2 - 120, 900, false);
    lv_obj_fade_in(name, 600, 150);
    lv_obj_fade_in(type, 600, 450);
  }
  label(g_splash, 0, 536, kWidth, word("splash_starting") + "...   " + g_state.version, Size::kSmall, kSoft, LV_TEXT_ALIGN_CENTER);
  lv_timer_t* timer = lv_timer_create(
      [](lv_timer_t*) {
        if (g_splash == nullptr) return;
        lv_anim_t fade;
        lv_anim_init(&fade);
        lv_anim_set_var(&fade, g_splash);
        lv_anim_set_exec_cb(&fade, set_opacity);
        lv_anim_set_values(&fade, 255, 0);
        lv_anim_set_duration(&fade, 350);
        lv_anim_set_completed_cb(&fade, [](lv_anim_t*) { close_splash(); });
        lv_anim_start(&fade);
      },
      static_cast<uint32_t>(milliseconds), nullptr);
  lv_timer_set_repeat_count(timer, 1);
}

void skip_splash() { close_splash(); }

bool start(std::function<State()> state, Actions actions) {
  if (lv_screen_active() == nullptr || !state) return false;
  g_source = std::move(state);
  g_actions = std::move(actions);
  take_state();
  lv_obj_t* screen = lv_screen_active();
  lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(screen, lv_color_hex(kBack), 0);
  g_header = box(screen, 0, 0, kWidth, kHeader, kBack, 0);
  g_content = box(screen, 0, kHeader, kWidth, kContent, kBack, 0);
  g_nav = box(screen, 0, kHeader + kContent, kWidth, kNav, kBack, 0);
  g_layer = box(screen, 0, 0, kWidth, kHeight, 0x000000, 0);
  lv_obj_set_style_bg_opa(g_layer, LV_OPA_80, 0);
  lv_obj_add_flag(g_layer, LV_OBJ_FLAG_CLICKABLE);   // nothing behind an overlay can be touched
  g_drawn_signature = signature(g_state);
  g_drawn_generation = g_state.generation;
  rebuild();
  lv_timer_create(tick, 500, nullptr);
  lv_timer_create(blink, 100, nullptr);
  if (g_actions.service_settings) {
    service_ui::Context context;
    context.batteries = [] { return g_state.snapshot.batteries; };
    context.now_ms = g_actions.service_now;
    context.wall_ms = g_actions.service_wall;
    context.settings = g_actions.service_settings;
    context.admin = [] { return may_set_up(); };
    context.load = g_actions.service_load;
    context.save = g_actions.service_save;
    context.entropy = g_actions.service_entropy;
    context.linked = [] { return g_state.link == Link::kOnline; };
    context.deliver = g_actions.service_deliver;
    context.approve = g_actions.service_approve;
    context.approval = g_actions.service_approval;
    context.camera_start = g_actions.camera_start;
    context.camera_stop = g_actions.camera_stop;
    context.camera_state = g_actions.camera_state;
    context.camera_picture = g_actions.camera_picture;
    context.camera_text = g_actions.camera_text;
    context.camera_simulated = g_actions.camera_simulated;
    // a session past its time reminds on the screen itself (never as an alert), and only where nothing else is being asked
    context.reminder = [](const std::string& line) {
      if (g_overlay != Overlay::kNone || service_ui::is_open() || scan_ui::stage_name() != std::string("closed")) return;
      lv_async_call([](void* data) {
        std::string* banner = static_cast<std::string*>(data);
        service_ui::show(g_state.language, *banner);
        delete banner;
      }, new std::string(line));
    };
    service_ui::init(std::move(context));
  }
  return true;
}

void choose_chart(int chart, int range, int zoom_level) {
  constexpr int kAll = static_cast<int>(kChartCount + kInverterChartCount);
  g_chart = static_cast<ChartId>(chart < 0 ? 0 : chart >= kAll ? kAll - 1 : chart);
  g_range = static_cast<std::size_t>(range < 0 ? 0 : range >= static_cast<int>(kRangeMinutes.size()) ? static_cast<int>(kRangeMinutes.size()) - 1 : range);
  g_zoom = clamped(ZoomState{zoom_level, 0});
  g_cursor_fraction = -1;
}

void choose_energy(int view, int tab) {
  g_energy_view = static_cast<std::size_t>(view < 0 ? 0 : view >= static_cast<int>(kEnergyRangeCount) ? static_cast<int>(kEnergyRangeCount) - 1 : view);
  g_energy_tab = static_cast<std::size_t>(tab < 0 ? 0 : tab >= static_cast<int>(kEnergyTabCount) ? static_cast<int>(kEnergyTabCount) - 1 : tab);
}

void refresh() {
  if (!g_source) return;
  take_state();
  if (g_page == Page::kHistory) take_history();
  if (g_page == Page::kCellCharts) take_cells();
  if (g_page == Page::kEnergy) take_energy();
  if (g_page == Page::kTopology) {
    ask_topology_now();
    take_topology();
  }
  g_drawn_signature = signature(g_state);
  g_drawn_generation = g_state.generation;
  rebuild();
}

void choose_firmware(const std::string& name) {
  pick_firmware(name);
  refresh();
}

void show(Page page, std::size_t battery, int module) {
  g_page = page;
  g_history_inverter = false;   // the charts shown by page are those of a stack
  if (page == Page::kFirmware && g_actions.fw_list) {
    g_fw_listing = g_actions.fw_list(g_fw_folder);
    g_fw_chosen.clear();
  }
  g_battery = battery;
  g_module = module;
  if (page == Page::kAlarmDetail) {   // the pictures of the simulator: `battery` is the place of the alarm in the list
    const std::vector<AlarmItem> alarms = alarms_of(g_state.snapshot, g_state.limits);
    if (battery < alarms.size()) g_alarm_pick = alarms[battery];
  }
  g_overlay = Overlay::kNone;
  refresh();
}

void open_pin() {
  g_digits.clear();
  g_notice = "";
  g_pin_then_operation = false;
  g_overlay = Overlay::kPin;
  refresh();
}

void open_new_pin() { ask_pin_for(Page::kSettings); refresh(); }

void open_scan() { scan_label(); }
void open_service() { service_open(); }

void type_pin(const std::string& digits) {
  g_digits = digits;
  refresh();
}

void ask(Operation operation) {
  g_operation = operation;
  g_overlay = Overlay::kAsk;
  refresh();
}

void show_order(int step) {
  g_order_second = false;
  g_notice = "";
  g_digits = step == 0 ? "2" : step == 2 ? "1234" : "";
  g_overlay = step == 0 ? Overlay::kOrderPort : step == 1 ? Overlay::kOrderSerial : step == 2 ? Overlay::kOrderPin : Overlay::kOrder;
  refresh();
}

void show_bank() {
  g_history_inverter = false;
  g_history_bank = true;
  g_page = Page::kHistory;
  g_overlay = Overlay::kNone;
  refresh();
}

void ask_silence(std::size_t notice) {
  if (!may_silence() || notice >= g_state.notices.list.size()) return;
  const Notice& picked = g_state.notices.list[notice];
  g_silence_id = silence::id_of(picked.equipment, picked.module);
  g_silence_want = picked.quiet != NoticeQuiet::kSilenced;
  g_overlay = Overlay::kSilenceAsk;
  refresh();
}

void answer_silence(bool yes) {
  order::wipe(g_digits);
  g_overlay = yes && may_silence() ? Overlay::kSilencePin : Overlay::kNone;
  refresh();
}

void close_overlay() {
  g_overlay = Overlay::kNone;
  g_pin_then_page = false;
  order::wipe(g_new_pin_first);
  refresh();
}

void show_inverter_chart() {
  g_history_inverter = true;
  g_history_bank = false;
  g_chart = ChartId::kInvPower;
  g_zoom = ZoomState{};
  g_cursor_fraction = -1;
  g_page = Page::kHistory;
  g_overlay = Overlay::kNone;
  refresh();
}

void scroll_to(int y) {
  lv_obj_update_layout(g_content);
  lv_obj_scroll_to_y(g_content, y, LV_ANIM_OFF);
}

void open_choice(const std::string& key) {
  for (const auto& [list, field] : g_lists)
    if (key == kSetupFields[field].key) {
      lv_dropdown_open(list);
      return;
    }
}

void edit(const std::string& key) {
  for (int i = 0; i < kSetupFieldCount; ++i)
    if (key == kSetupFields[i].key && !kSetupFields[i].toggle) {
      g_field = i;
      g_refused = false;
      g_overlay = Overlay::kEdit;
    }
  refresh();
}

}  // namespace armor::solarhmi::ui
