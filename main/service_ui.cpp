// ARMOR-NODE-SOLAR-HMI - the battery service mode on the glass (LVGL 9, 1024 x 600). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "service_ui.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

#include "battery_code.hpp"
#include "lvgl.h"
#include "scan_ui.hpp"
#include "screen_text.hpp"

LV_FONT_DECLARE(lv_font_montserrat_24)
LV_FONT_DECLARE(solar_font_latin_s)
LV_FONT_DECLARE(solar_font_latin_m)
LV_FONT_DECLARE(solar_font_ja_s)
LV_FONT_DECLARE(solar_font_ja_m)
LV_FONT_DECLARE(solar_font_zh_s)
LV_FONT_DECLARE(solar_font_zh_m)

namespace armor::solarhmi::service_ui {
namespace {

constexpr std::uint32_t kBack = 0x0B1220, kPanel = 0x162033, kPanelHigh = 0x22304A, kInk = 0xF1F5F9, kSoft = 0x9FB0C7, kAccent = 0x38BDF8, kOk = 0x22C55E, kWarn = 0xF59E0B, kAlarm = 0xEF4444;
constexpr int kWidth = 1024, kMargin = 24, kBody = kWidth - 2 * kMargin;
constexpr int kTop = 100, kFooter = 524, kFooterH = 60;
constexpr std::uint32_t kTickMs = 500, kEngineMs = 1000;
constexpr std::int64_t kSaveEveryMs = 60000;

enum class Page { kClosed, kHome, kStart, kSession, kAdmin };

Context g_ctx;
bool g_ready = false;
service::Machine g_machine;
lv_timer_t* g_engine = nullptr;
std::string g_saved;
bool g_save_failed = false;
std::int64_t g_checkpoint_ms = 0;

lv_obj_t* g_screen = nullptr;
lv_obj_t* g_previous = nullptr;
lv_timer_t* g_timer = nullptr;
Page g_page = Page::kClosed;
std::size_t g_language = 0;
std::string g_banner, g_message, g_signature;
bool g_message_good = false;

// the start page
std::string g_node, g_device;
service::Case g_case = service::Case::kShort;
int g_minutes = 60, g_position = 0;
std::string g_qr_battery;
// the session page
std::string g_snode, g_sdevice;
// the administrator's page: what was typed (never saved) and the page it returns to
std::string g_admin_name, g_admin_pin;
bool g_typing_pin = false, g_cancel_asked = false;
Page g_admin_back = Page::kHome;

std::vector<std::function<void()>> g_touch;                   // what each button of the page does
std::vector<std::pair<std::string, std::size_t>> g_named;     // the names the simulator touches them by

std::string_view language() { return text::kLanguages[g_language]; }
std::string word(const std::string& key) { return std::string(text::word(key, language())); }
std::string fill(const std::string& key, const std::string& first, const std::string& second = std::string()) { return text::fill(word(key), first, second); }
const lv_font_t* small_font() { return language() == "ja" ? &solar_font_ja_s : language() == "zh" ? &solar_font_zh_s : &solar_font_latin_s; }
const lv_font_t* normal_font() { return language() == "ja" ? &solar_font_ja_m : language() == "zh" ? &solar_font_zh_m : &solar_font_latin_m; }

std::int64_t now() { return g_ctx.now_ms ? g_ctx.now_ms() : 0; }
std::int64_t wall() { return g_ctx.wall_ms ? g_ctx.wall_ms() : 0; }
service::Settings settings() { return g_ctx.settings ? g_ctx.settings() : service::Settings{}; }
bool admin() { return g_ctx.admin && g_ctx.admin(); }

// The words of a refusal code of the core; a code without words is shown as it is.
std::string refusal(const std::string& code) {
  const std::string key = "sv_r_" + code;
  return text::known_key(key) ? word(key) : code;
}

const char* case_key(service::Case c) {
  switch (c) {
    case service::Case::kShort: return "sv_case_short";
    case service::Case::kLong: return "sv_case_long";
    case service::Case::kSwap: return "sv_case_swap";
    case service::Case::kAdd: return "sv_case_add";
    case service::Case::kMoveOut: return "sv_case_move_out";
    case service::Case::kMoveIn: return "sv_case_move_in";
  }
  return "sv_case_short";
}

// ---- what the groups say ----------------------------------------------------------------------------------------------------------------------------

service::GroupView view_of(const std::string& node, const std::string& device) {
  service::GroupView view;
  if (!g_ctx.batteries) return view;
  for (const Battery& b : g_ctx.batteries()) {
    if (b.node != node || b.device != device) continue;
    view.known = true;
    view.stale = b.stale;
    if (b.current_a) view.current_a = *b.current_a;
    for (const Module& m : b.stack) {
      if (!m.present || m.absent || m.n < 1 || m.n > service::kMaxModules) continue;
      service::Seen seen;
      seen.n = m.n;
      seen.serial = m.serial;
      seen.voltage_mv = m.voltage_v ? static_cast<int>(std::lround(*m.voltage_v * 1000.0)) : -1;
      view.seen.push_back(seen);
    }
    break;
  }
  return view;
}

const Battery* group_named(const std::vector<Battery>& all, const std::string& node, const std::string& device) {
  for (const Battery& b : all)
    if (b.node == node && b.device == device) return &b;
  return nullptr;
}

void save_now() {
  if (!g_ready || !g_ctx.save) return;
  const std::string json = g_machine.to_json();
  if (json == g_saved) return;
  if (g_ctx.save(json)) {   // only what was kept counts as saved: a failed write is tried again
    g_saved = json;
    g_save_failed = false;
  } else {
    g_save_failed = true;
  }
}

void dirty() { g_signature.clear(); }

// Whether the oldest order waits for an administrator's name and PIN.
bool waiting_admin() {
  if (!settings().admin_confirm || !g_ctx.approve || !g_machine.front_needs_admin()) return false;
  return !g_ctx.approval || !g_ctx.approval().approved;
}

void wipe_typed() {
  for (std::string* secret : {&g_admin_name, &g_admin_pin}) {
    volatile char* bytes = secret->empty() ? nullptr : &(*secret)[0];
    for (std::size_t i = 0; i < secret->size(); ++i) bytes[i] = 0;
    secret->clear();
  }
}

// ---- the engine: it runs while the screen is on, whether the view is open or not ---------------------------------------------------------------------------

void engine() {
  if (!g_ready) return;
  const service::Settings s = settings();
  const std::int64_t t = now();
  std::vector<std::pair<std::string, std::string>> open;
  for (const service::Session& session : g_machine.sessions())
    if (!service::is_final(session.phase)) open.emplace_back(session.node, session.device);
  for (const auto& [node, device] : open) g_machine.observe(node, device, view_of(node, device), s, t, wall());
  g_machine.tick(t);
  if (g_ctx.deliver && g_machine.pending() > 0) {
    const service_delivery::Handover gone = g_ctx.deliver(g_machine.outbox().front(), s.admin_confirm && g_machine.front_needs_admin());
    if (gone == service_delivery::Handover::kTaken) g_machine.outbox_sent(1);
    else if (gone == service_delivery::Handover::kLetGo) {
      g_machine.outbox_refused();
      if (g_ctx.reminder) g_ctx.reminder(word("sv_full"));   // said on the screen at once, not only on the page of the mode
    }
  }
  for (const auto& [node, device] : open)
    if (g_machine.take_reminder(node, device, s, t) && g_ctx.reminder) g_ctx.reminder(fill("sv_reminder", node + " / " + device));
  if (t - g_checkpoint_ms >= kSaveEveryMs) {
    g_machine.checkpoint(t);
    g_checkpoint_ms = t;
  }
  save_now();
}

void engine_cb(lv_timer_t*) { engine(); }

// ---- the touches --------------------------------------------------------------------------------------------------------------------------------------

void on_press(lv_event_t* event) {
  const std::size_t index = static_cast<std::size_t>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  lv_async_call([](void* data) {
    const std::size_t at = static_cast<std::size_t>(reinterpret_cast<std::intptr_t>(data));
    if (g_screen != nullptr && at < g_touch.size()) {
      const std::function<void()> action = g_touch[at];   // the page may be rebuilt by the action
      action();
    }
  }, reinterpret_cast<void*>(static_cast<std::intptr_t>(index)));
}

lv_obj_t* box(lv_obj_t* parent, int x, int y, int w, int h, std::uint32_t colour, int radius = 8) {
  lv_obj_t* object = lv_obj_create(parent);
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

lv_obj_t* label(lv_obj_t* parent, int x, int y, int width, const std::string& value, const lv_font_t* font, std::uint32_t colour, lv_text_align_t align = LV_TEXT_ALIGN_LEFT) {
  lv_obj_t* object = lv_label_create(parent);
  lv_obj_set_pos(object, x, y);
  lv_obj_set_width(object, width);
  lv_obj_set_style_text_font(object, font, 0);
  lv_obj_set_style_text_color(object, lv_color_hex(colour), 0);
  lv_obj_set_style_text_align(object, align, 0);
  lv_label_set_long_mode(object, LV_LABEL_LONG_MODE_DOTS);
  lv_obj_set_height(object, lv_font_get_line_height(font));
  lv_label_set_text(object, value.c_str());
  return object;
}

// A text that wraps over `lines` lines at most: its box has that height, so what it holds never reaches what is drawn below.
lv_obj_t* paragraph(lv_obj_t* parent, int x, int y, int width, int lines, const std::string& value, const lv_font_t* font, std::uint32_t colour) {
  lv_obj_t* object = label(parent, x, y, width, "", font, colour);
  lv_label_set_long_mode(object, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_height(object, lv_font_get_line_height(font) * lines + 2 * (lines - 1));
  lv_label_set_text(object, value.c_str());
  return object;
}

// A button; `name` is what the screen simulator touches it by.
lv_obj_t* button(lv_obj_t* parent, int x, int y, int w, int h, const std::string& value, std::uint32_t colour, std::uint32_t ink, std::function<void()> action, const std::string& name = std::string(),
                 bool small = false) {
  lv_obj_t* object = box(parent, x, y, w, h, colour);
  lv_obj_add_flag(object, LV_OBJ_FLAG_CLICKABLE);
  const std::size_t index = g_touch.size();
  g_touch.push_back(std::move(action));
  if (!name.empty()) g_named.emplace_back(name, index);
  lv_obj_add_event_cb(object, on_press, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<std::intptr_t>(index)));
  lv_obj_set_style_bg_opa(object, LV_OPA_70, LV_STATE_PRESSED);
  const lv_font_t* font = small ? small_font() : normal_font();
  label(object, 8, (h - lv_font_get_line_height(font)) / 2, w - 16, value, font, ink, LV_TEXT_ALIGN_CENTER);
  return object;
}

// A list that scrolls, for what may be longer than the room.
lv_obj_t* scroller(lv_obj_t* parent, int x, int y, int w, int h) {
  lv_obj_t* object = lv_obj_create(parent);
  lv_obj_remove_style_all(object);
  lv_obj_set_pos(object, x, y);
  lv_obj_set_size(object, w, h);
  lv_obj_add_flag(object, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(object, LV_DIR_VER);
  return object;
}

// ---- the stickers ----------------------------------------------------------------------------------------------------------------------------------------

void read_stickers(const std::string& title, std::function<std::string(const std::string&)> accept) {
  if (!g_ctx.camera_start) return;
  scan_ui::Context context;
  context.start = g_ctx.camera_start;
  context.stop = g_ctx.camera_stop;
  context.state = g_ctx.camera_state;
  context.picture = g_ctx.camera_picture;
  context.text = g_ctx.camera_text;
  context.batteries = g_ctx.batteries;
  context.simulated = g_ctx.camera_simulated;
  context.accept = std::move(accept);
  context.accepted = [] { dirty(); };
  context.closed = [] { dirty(); };
  context.title = title;
  scan_ui::show(std::move(context), std::string(language()));
}

// What a sticker read on the start page means: the sticker of the slot of this group chooses the address, the label of a battery chooses the module that has that serial.
std::string sticker_for_start(const std::string& text_read) {
  const std::vector<Battery> all = g_ctx.batteries ? g_ctx.batteries() : std::vector<Battery>{};
  const Battery* group = group_named(all, g_node, g_device);
  if (const auto slot = battery_code::slot_decode(text_read)) {
    if (slot->node != g_node || slot->device != g_device) return word("sv_st_slot_wrong");
    g_position = slot->position;
    g_message = word("sv_st_slot_ok");
    g_message_good = true;
    return std::string();
  }
  if (const auto code = battery_code::decode(text_read)) {
    if (group != nullptr)
      for (const Module& m : group->stack)
        if (!m.serial.empty() && m.serial == code->serial) {
          g_position = m.n;
          g_qr_battery = code->serial;
          g_message = word("sv_st_bat_ok");
          g_message_good = true;
          return std::string();
        }
    if (g_case == service::Case::kMoveOut || g_case == service::Case::kMoveIn || g_case == service::Case::kAdd) {
      if (service::serial_ok(code->serial)) {   // a battery that is not in this group: the one to move in, or to add
        g_qr_battery = code->serial;
        g_message = word("sv_st_bat_ok");
        g_message_good = true;
        return std::string();
      }
    }
    return word("sv_st_bat_wrong");
  }
  return word("sv_st_other");
}

// A sticker read during a session: the machine says whether it fits.
std::string sticker_for_session(const std::string& text_read) {
  switch (g_machine.read_sticker(g_snode, g_sdevice, text_read)) {
    case service::Sticker::kSlotOk: g_message = word("sv_st_slot_ok"); g_message_good = true; return std::string();
    case service::Sticker::kBatteryOk: g_message = word("sv_st_bat_ok"); g_message_good = true; return std::string();
    case service::Sticker::kSlotWrong: return word("sv_st_slot_wrong");
    case service::Sticker::kBatteryWrong: return word("sv_st_bat_wrong");
    case service::Sticker::kNotOurs: break;
  }
  return word("sv_st_other");
}

// ---- the pages ---------------------------------------------------------------------------------------------------------------------------------------------

void go(Page page) {
  if (g_page == Page::kAdmin && page != Page::kAdmin) wipe_typed();
  g_cancel_asked = false;
  g_page = page;
  g_message.clear();
  g_message_good = false;
  dirty();
}

void admin_button(lv_obj_t* parent, int x, Page from);
void footer_back(lv_obj_t* parent, Page to) {
  button(parent, kMargin, kFooter, 170, kFooterH, word("back"), kPanel, kInk, [to] {
    if (to == Page::kClosed) close();
    else go(to);
  }, "back");
}

std::string group_line(const std::string& node, const std::string& device, std::size_t count) { return node + " / " + device + "  -  " + text::fill(word("sv_modules"), std::to_string(count)); }

int minutes_of(std::int64_t ms) { return static_cast<int>(ms / 60000); }

std::string session_line(const service::Session& s) {
  std::string line = s.node + " / " + s.device + "  -  " + word(case_key(s.kase)) + "  -  " + fill("sv_elapsed", std::to_string(minutes_of(s.elapsed(now()))), std::to_string(minutes_of(s.expected_ms)));
  if (s.overdue) line += "  !";
  return line;
}

void build_home(lv_obj_t* root) {
  const service::Settings s = settings();
  int y = kTop;
  if (!s.local) {
    paragraph(root, kMargin, y, kBody, 2, word("sv_off"), normal_font(), kWarn);
    y += 64;
  }
  std::vector<const service::Session*> open;
  for (const service::Session& session : g_machine.sessions()) open.push_back(&session);
  label(root, kMargin, y, kBody, word("sv_open_sessions"), small_font(), kSoft);
  y += 26;
  if (open.empty()) {
    label(root, kMargin, y, kBody, word("sv_none_open"), small_font(), kSoft);
    y += 30;
  }
  for (const service::Session* session : open) {
    const std::string node = session->node, device = session->device;
    const bool final = service::is_final(session->phase);
    button(root, kMargin, y, kBody, 48, session_line(*session), session->overdue ? kWarn : final ? kPanel : kPanelHigh, session->overdue ? kBack : kInk, [node, device] {
      g_snode = node;
      g_sdevice = device;
      go(Page::kSession);
    }, "session:" + node + ":" + device, true);
    y += 54;
  }
  y += 6;
  label(root, kMargin, y, kBody, word("sv_groups"), small_font(), kSoft);
  y += 26;
  const int room = kFooter - 36 - y;
  const std::vector<Battery> all = g_ctx.batteries ? g_ctx.batteries() : std::vector<Battery>{};
  if (all.empty()) {
    paragraph(root, kMargin, y, kBody, 2, word("sv_no_groups"), small_font(), kSoft);
  } else if (room >= 48) {
    lv_obj_t* list = scroller(root, kMargin, y, kBody, room);
    int at = 0;
    for (const Battery& b : all) {
      const std::string node = b.node, device = b.device;
      button(list, 0, at, kBody - 12, 44, group_line(node, device, b.stack.size()), kPanel, s.local ? kInk : kSoft, [node, device, s] {
        if (!s.local) {
          g_message = word("sv_r_local_off");
          dirty();
          return;
        }
        g_node = node;
        g_device = device;
        g_case = service::Case::kShort;
        g_minutes = settings().default_minutes;
        g_position = 0;
        g_qr_battery.clear();
        go(Page::kStart);
      }, "group:" + node + ":" + device, true);
      at += 50;
    }
  }
  footer_back(root, Page::kClosed);
  std::string note;
  if (g_machine.pending() > 0) note = text::fill(word("sv_pending"), std::to_string(g_machine.pending())) + "  ";
  if (g_machine.orders_lost()) note += word("sv_full") + "  ";
  if (!g_ctx.linked || !g_ctx.linked()) note += word("sv_no_server");
  const bool wait = waiting_admin();
  if (wait) admin_button(root, 214, Page::kHome);
  else paragraph(root, 214, kFooter, kWidth - 214 - kMargin, 2, note, small_font(), g_machine.orders_lost() ? kWarn : kSoft);
  if (wait && !note.empty()) label(root, kMargin, kFooter - 60, kBody, note, small_font(), g_machine.orders_lost() ? kWarn : kSoft);
  if (!g_message.empty()) label(root, kMargin, kFooter - 30, kBody, g_message, small_font(), g_message_good ? kOk : kWarn);
}

void begin_session() {
  service::StartRequest r;
  r.node = g_node;
  r.device = g_device;
  r.kase = g_case;
  r.position = g_position;
  r.battery = g_qr_battery;
  r.minutes = g_minutes;
  r.admin = admin();
  r.entropy = g_ctx.entropy ? g_ctx.entropy() : 0;
  r.wall_ms = wall();
  const std::string why = g_machine.start(r, view_of(g_node, g_device), settings(), now());
  if (why.empty()) {
    g_snode = g_node;
    g_sdevice = g_device;
    save_now();
    go(Page::kSession);
    return;
  }
  g_message = refusal(why);
  g_message_good = false;
  dirty();
}

void build_start(lv_obj_t* root) {
  const std::vector<Battery> all = g_ctx.batteries ? g_ctx.batteries() : std::vector<Battery>{};
  const Battery* group = group_named(all, g_node, g_device);
  label(root, kMargin, kTop - 8, kBody, g_node + " / " + g_device, small_font(), kSoft);
  label(root, kMargin, kTop + 18, 380, word("sv_case"), small_font(), kSoft);
  if (!admin()) label(root, 424, kTop + 18, kBody - 400, "* " + word("sv_pin_needed"), small_font(), kSoft, LV_TEXT_ALIGN_RIGHT);
  const service::Case cases[6] = {service::Case::kShort, service::Case::kLong, service::Case::kSwap, service::Case::kAdd, service::Case::kMoveOut, service::Case::kMoveIn};
  const int w = (kBody - 16) / 3;
  for (int i = 0; i < 6; ++i) {
    const service::Case c = cases[i];
    const bool locked = (c == service::Case::kLong || c == service::Case::kSwap || c == service::Case::kMoveOut || c == service::Case::kMoveIn) && !admin();
    std::string text_of = word(case_key(c));
    if (locked) text_of += " *";
    button(root, kMargin + (i % 3) * (w + 8), kTop + 44 + (i / 3) * 52, w, 46, text_of, g_case == c ? kAccent : kPanel, g_case == c ? kBack : locked ? kSoft : kInk, [c] {
      g_case = c;
      if (c == service::Case::kAdd || c == service::Case::kMoveIn) g_position = 0;
      g_message.clear();
      dirty();
    }, std::string("case:") + service::name(c), true);
  }
  label(root, kMargin, kTop + 152, kBody, word("sv_time"), small_font(), kSoft);
  const int presets[4] = {30, 60, 180, 1440};
  for (int i = 0; i < 4; ++i) {
    const int m = presets[i];
    const std::string text_of = m >= 60 ? text::fill(word("sv_hour"), std::to_string(m / 60)) : text::fill(word("sv_min"), std::to_string(m));
    button(root, kMargin + i * ((kBody - 24) / 4 + 8), kTop + 178, (kBody - 24) / 4, 40, text_of, g_minutes == m ? kAccent : kPanel, g_minutes == m ? kBack : kInk, [m] {
      g_minutes = m;
      dirty();
    }, "minutes:" + std::to_string(m), true);
  }
  const bool slot = g_case == service::Case::kShort || g_case == service::Case::kLong || g_case == service::Case::kSwap || g_case == service::Case::kMoveOut;
  if (slot) {
    label(root, kMargin, kTop + 226, kBody, word("sv_pick_slot"), small_font(), kSoft);
    if (group != nullptr) {
      lv_obj_t* list = scroller(root, kMargin, kTop + 252, kBody, 130);
      int index = 0;
      for (const Module& m : group->stack) {
        const int n = m.n;
        const std::string text_of = fill("sv_slot_line", std::to_string(n), m.serial.empty() ? word("sv_no_serial") : m.serial);
        button(list, (index % 2) * ((kBody - 12) / 2 + 4), (index / 2) * 40, (kBody - 12) / 2 - 4, 36, text_of, g_position == n ? kAccent : kPanel, g_position == n ? kBack : kInk, [n] {
          g_position = n;
          g_message.clear();
          dirty();
        }, "slot:" + std::to_string(n), true);
        ++index;
      }
    }
  }
  if (!g_message.empty()) label(root, kMargin, kFooter - 30, kBody, g_message, small_font(), g_message_good ? kOk : kWarn);
  else if (service::detail::admin_case(g_case)) label(root, kMargin, kFooter - 30, kBody, word(settings().admin_confirm ? "sv_note_admin" : "sv_note_studio"), small_font(), kWarn);
  footer_back(root, Page::kHome);
  if (g_ctx.camera_start) {
    button(root, 204, kFooter, 300, kFooterH, word("sv_read_sticker"), kPanelHigh, kInk, [] {
      read_stickers(word("sv_scan_title"), [](const std::string& read) { return sticker_for_start(read); });
    }, "sticker");
  }
  button(root, 524, kFooter, kWidth - 524 - kMargin, kFooterH, word("sv_begin"), kAccent, kBack, [] { begin_session(); }, "begin");
}

// ---- the session ---------------------------------------------------------------------------------------------------------------------------------------------

std::string instruction_for(const service::Session& s) {
  const bool puts_in = s.kase == service::Case::kAdd || s.kase == service::Case::kMoveIn;
  switch (s.phase) {
    case service::Phase::kPreparing: return word("sv_do_preparing");
    case service::Phase::kGroupOff: return word(puts_in ? "sv_do_in" : "sv_do_out");
    case service::Phase::kRemoved: return word(puts_in ? "sv_do_added" : "sv_do_removed");
    case service::Phase::kRewired: return word("sv_do_rewired");
    case service::Phase::kGroupOn: return word("sv_do_group_on");
    case service::Phase::kVerifying: return word("sv_do_verifying");
    case service::Phase::kAwaitingAnswer: break;
    case service::Phase::kClosed: return word(std::string("sv_o_") + (s.outcome == service::Outcome::kNone ? "retired" : service::name(s.outcome)));
    case service::Phase::kCancelled: return word("sv_cancelled");
  }
  switch (s.question) {
    case service::Question::kOverdue: return word("sv_q_overdue");
    case service::Question::kSerialNew: return fill("sv_q_serial_new", s.new_serial.empty() ? "?" : s.new_serial);
    case service::Question::kSerialMissing: return word("sv_q_serial_missing");
    case service::Question::kCountMismatch: return word("sv_q_count_mismatch");
    case service::Question::kVoltageMismatch: return fill("sv_q_voltage_mismatch", std::to_string(s.voltage_delta_mv));
    case service::Question::kCableCheck: return word("sv_q_cable_check");
    case service::Question::kSerialConflict: return word("sv_q_serial_conflict");
    case service::Question::kNone: break;
  }
  return std::string();
}

std::string group_data_line(const service::Session& s) {
  switch (s.group_data) {
    case service::GroupData::kReading: return word("sv_gd_reading");
    case service::GroupData::kPartial: return fill("sv_gd_partial", std::to_string(s.blind_from));
    case service::GroupData::kNone: return word("sv_gd_none");
  }
  return std::string();
}

std::string warnings_text(const service::Session& s) {
  std::string out;
  for (const service::Warning w : s.warnings) {
    if (!out.empty()) out += "\n";
    out += "- " + word(std::string("sv_w_") + service::name(w));
  }
  return out;
}

std::string seen_text(const service::Session& s) {
  std::string out = word("sv_seen") + ": ";
  for (std::size_t i = 0; i < s.seen.size(); ++i) {
    const std::string& serial = s.seen[i].serial;   // the end of a serial tells batteries apart; the whole one is in the book
    out += (i == 0 ? "" : "   ") + std::to_string(s.seen[i].n) + " " + (serial.empty() ? std::string("-") : serial.size() > 8 ? serial.substr(serial.size() - 8) : serial);
  }
  return out;
}

void do_step(service::Phase to) {
  const std::string why = g_machine.step(g_snode, g_sdevice, to, settings(), now(), wall());
  g_message = why.empty() ? std::string() : refusal(why);
  g_message_good = false;
  save_now();
  dirty();
}

void do_answer(service::Answer a, const std::string& qr = std::string()) {
  const std::string why = g_machine.answer(g_snode, g_sdevice, a, qr, admin(), settings(), now(), wall());
  g_message = why.empty() ? std::string() : refusal(why);
  g_message_good = false;
  save_now();
  dirty();
}

void build_session(lv_obj_t* root) {
  const service::Session* found = nullptr;
  for (const service::Session& s : g_machine.sessions())
    if (s.node == g_snode && s.device == g_sdevice && (found == nullptr || !service::is_final(s.phase))) found = &s;
  if (found == nullptr) {   // dismissed from somewhere else: back to the list
    g_page = Page::kHome;
    build_home(root);
    return;
  }
  const service::Session& s = *found;
  const bool final = service::is_final(s.phase);
  label(root, kMargin, kTop - 8, 640, s.node + " / " + s.device + "  -  " + word(case_key(s.kase)), normal_font(), kAccent);
  if (!final) label(root, 680, kTop - 4, kWidth - 680 - kMargin, fill("sv_elapsed", std::to_string(minutes_of(s.elapsed(now()))), std::to_string(minutes_of(s.expected_ms))), small_font(), s.overdue ? kWarn : kSoft, LV_TEXT_ALIGN_RIGHT);
  if (!final) label(root, kMargin, kTop + 30, kBody, group_data_line(s), small_font(), s.group_data == service::GroupData::kReading ? kOk : kWarn);
  paragraph(root, kMargin, kTop + 62, kBody, 3, instruction_for(s), normal_font(), s.phase == service::Phase::kAwaitingAnswer ? kWarn : kInk);
  const bool early = s.phase == service::Phase::kPreparing || s.phase == service::Phase::kGroupOff || s.phase == service::Phase::kRemoved || s.phase == service::Phase::kRewired;
  if (!final && early) paragraph(root, kMargin, kTop + 162, kBody, 5, warnings_text(s), small_font(), kSoft);
  if (!final && !early && !s.seen.empty()) paragraph(root, kMargin, kTop + 162, kBody, 3, seen_text(s), small_font(), kSoft);
  if (!g_message.empty()) paragraph(root, kMargin, kFooter - 100, kBody, 1, g_message, small_font(), g_message_good ? kOk : kWarn);

  // the row of the answers or of the second step
  const int row = kFooter - 70;
  if (s.phase == service::Phase::kAwaitingAnswer) {
    const service::Answer all[6] = {service::Answer::kKeepWaiting, service::Answer::kLeaveRetired, service::Answer::kNewBattery, service::Answer::kMissingBattery, service::Answer::kAcceptVoltage,
                                    service::Answer::kCheckCable};
    int x = kMargin;
    for (const service::Answer a : all) {
      if (!service::answer_fits(s.question, a)) continue;
      if (a == service::Answer::kNewBattery && !(s.kase == service::Case::kSwap || s.kase == service::Case::kAdd || s.kase == service::Case::kMoveIn)) continue;
      if (a == service::Answer::kNewBattery && !g_ctx.camera_start) continue;   // a new battery is registered by its QR only
      const int w = 316;
      button(root, x, row, w, 56, word(std::string("sv_a_") + service::name(a)), a == service::Answer::kNewBattery ? kAccent : kPanelHigh, a == service::Answer::kNewBattery ? kBack : kInk, [a] {
        if (a == service::Answer::kNewBattery) {
          read_stickers(word("sv_scan_new"), [](const std::string& read) {
            const std::string why = g_machine.answer(g_snode, g_sdevice, service::Answer::kNewBattery, read, admin(), settings(), now(), wall());
            if (why.empty()) {
              save_now();
              return std::string();
            }
            return refusal(why);
          });
        } else {
          do_answer(a);
        }
      }, std::string("answer:") + service::name(a));
      x += w + 14;
    }
  } else if (s.phase == service::Phase::kRemoved && (s.kase == service::Case::kLong || s.kase == service::Case::kMoveOut)) {
    button(root, kMargin, row, 420, 56, word("sv_b_rewired"), kPanelHigh, kInk, [] { do_step(service::Phase::kRewired); }, "rewired");
  }

  footer_back(root, Page::kHome);
  if (final) {
    const std::string id = s.id;
    button(root, kWidth - 300 - kMargin, kFooter, 300, kFooterH, word("sv_b_done"), kAccent, kBack, [id] {
      g_machine.dismiss(id);
      save_now();
      go(Page::kHome);
    }, "done");
    return;
  }
  if (waiting_admin()) admin_button(root, 204, Page::kSession);
  int x = waiting_admin() ? 446 : 204;
  if (g_ctx.camera_start && !waiting_admin()) {
    button(root, x, kFooter, 230, kFooterH, word("sv_read_sticker"), kPanelHigh, kInk, [] {
      read_stickers(word("sv_scan_title"), [](const std::string& read) { return sticker_for_session(read); });
    }, "sticker", true);
    x += 242;
  }
  // a cancel takes two touches: it is beside the buttons that move the session on
  button(root, x, kFooter, 210, kFooterH, word(g_cancel_asked ? "sv_b_cancel_again" : "sv_b_cancel"), g_cancel_asked ? kAlarm : kPanel, g_cancel_asked ? kBack : kAlarm, [] {
    if (!g_cancel_asked) {
      g_cancel_asked = true;
      dirty();
      return;
    }
    g_cancel_asked = false;
    g_machine.cancel(g_snode, g_sdevice, "cancelled", now(), wall());
    save_now();
    dirty();
  }, "cancel", true);
  const int primary_x = 668;
  switch (s.phase) {
    case service::Phase::kPreparing: button(root, primary_x, kFooter, kWidth - primary_x - kMargin, kFooterH, word("sv_b_group_off"), kAccent, kBack, [] { do_step(service::Phase::kGroupOff); }, "next"); break;
    case service::Phase::kGroupOff:
      button(root, primary_x, kFooter, kWidth - primary_x - kMargin, kFooterH, word(s.kase == service::Case::kAdd || s.kase == service::Case::kMoveIn ? "sv_b_in" : "sv_b_out"), kAccent, kBack,
             [] { do_step(service::Phase::kRemoved); }, "next");
      break;
    case service::Phase::kRemoved:
    case service::Phase::kRewired: button(root, primary_x, kFooter, kWidth - primary_x - kMargin, kFooterH, word("sv_b_group_on"), kAccent, kBack, [] { do_step(service::Phase::kGroupOn); }, "next"); break;
    default: break;
  }
}

// ---- the administrator's name and PIN ------------------------------------------------------------------------------------------------------------------------

void admin_button(lv_obj_t* parent, int x, Page from) {
  button(parent, x, kFooter, x == 214 ? 420 : 230, kFooterH, word("sv_admin_button"), kWarn, kBack, [from] {
    g_admin_back = from;
    wipe_typed();
    g_typing_pin = false;
    go(Page::kAdmin);
  }, "admin", true);
}

void build_admin(lv_obj_t* root) {
  paragraph(root, kMargin, kTop - 8, kBody, 2, word("sv_admin_title"), small_font(), kSoft);
  if (g_ctx.approval) {
    const service_delivery::Approval problem = g_ctx.approval().problem;
    if (problem != service_delivery::Approval::kNone)
      label(root, kMargin, kTop + 44, kBody, word(problem == service_delivery::Approval::kLocked ? "sv_admin_locked" : "sv_admin_wrong"), small_font(), kWarn);
  }
  const int half = (kBody - 16) / 2;
  for (int i = 0; i < 2; ++i) {
    const bool pin = i == 1;
    const std::string shown = word(pin ? "sv_admin_pin" : "sv_admin_name") + ": " + (pin ? std::string(g_admin_pin.size(), '*') : g_admin_name);
    button(root, kMargin + i * (half + 16), kTop + 74, half, 48, shown, g_typing_pin == pin ? kPanelHigh : kPanel, kInk, [pin] {
      g_typing_pin = pin;
      dirty();
    }, pin ? "admin:pin" : "admin:name", true);
  }
  lv_obj_t* area = lv_textarea_create(root);
  lv_obj_set_pos(area, kMargin, kTop + 132);
  lv_obj_set_size(area, kBody, 48);
  lv_textarea_set_one_line(area, true);
  lv_textarea_set_password_mode(area, g_typing_pin);
  lv_textarea_set_max_length(area, g_typing_pin ? 10 : 40);
  lv_textarea_set_text(area, (g_typing_pin ? g_admin_pin : g_admin_name).c_str());
  lv_obj_t* keys = lv_keyboard_create(root);
  lv_obj_set_size(keys, kBody, 220);
  lv_obj_align(keys, LV_ALIGN_TOP_LEFT, kMargin, kTop + 190);
  lv_obj_set_style_text_font(keys, &lv_font_montserrat_24, 0);
  lv_keyboard_set_textarea(keys, area);
  if (g_typing_pin) lv_keyboard_set_mode(keys, LV_KEYBOARD_MODE_NUMBER);
  lv_obj_add_event_cb(area, [](lv_event_t* event) {
    // the page is not built again while typing: the text is only kept
    (g_typing_pin ? g_admin_pin : g_admin_name) = lv_textarea_get_text(static_cast<lv_obj_t*>(lv_event_get_target(event)));
  }, LV_EVENT_VALUE_CHANGED, nullptr);
  footer_back(root, g_admin_back);
  button(root, 524, kFooter, kWidth - 524 - kMargin, kFooterH, word("sv_admin_send"), kAccent, kBack, [] {
    if (g_admin_name.empty() || g_admin_pin.size() < 4 || !g_ctx.approve) return;
    g_ctx.approve(g_admin_name, g_admin_pin);
    go(g_admin_back);
  }, "admin:send");
}

// What is drawn depends on this text: the page is built again only when it changes.
std::string signature() {
  std::string sig = std::to_string(static_cast<int>(g_page)) + "|" + g_message + "|" + std::to_string(g_machine.pending()) + "|" + std::to_string(g_machine.sessions().size());
  sig += waiting_admin() ? "|admin" : "|";
  sig += g_save_failed ? "|unsaved" : "|";
  sig += g_cancel_asked ? "|cancel" : "|";
  if (g_ctx.approval) sig += std::to_string(static_cast<int>(g_ctx.approval().problem));
  if (g_page == Page::kAdmin) sig += (g_typing_pin ? "|pin" : "|name");
  for (const service::Session& s : g_machine.sessions())
    sig += "|" + s.node + s.device + service::name(s.phase) + service::name(s.question) + service::name(s.group_data) + (s.overdue ? "o" : "-") + std::to_string(s.seen.size()) + s.new_serial +
           std::to_string(minutes_of(s.elapsed(now())));
  return sig;
}

void build() {
  if (g_screen == nullptr) return;
  lv_obj_clean(g_screen);
  g_touch.clear();
  g_named.clear();
  label(g_screen, kMargin, 14, kBody, word("sv_title"), normal_font(), kAccent);
  if (g_save_failed) paragraph(g_screen, kMargin, 52, kBody, 1, word("sv_not_saved"), small_font(), kAlarm);
  else if (!g_banner.empty()) paragraph(g_screen, kMargin, 52, kBody, 1, g_banner, small_font(), kWarn);
  switch (g_page) {
    case Page::kHome: build_home(g_screen); break;
    case Page::kStart: build_start(g_screen); break;
    case Page::kSession: build_session(g_screen); break;
    case Page::kAdmin: build_admin(g_screen); break;
    case Page::kClosed: break;
  }
  g_signature = signature();
}

void ui_tick(lv_timer_t*) {
  if (g_screen == nullptr) return;
  if (g_signature != signature()) build();
}

}  // namespace

void init(Context context) {
  g_ctx = std::move(context);
  g_ready = true;
  g_saved.clear();
  if (g_ctx.load) {
    const std::string saved = g_ctx.load();
    if (!saved.empty() && g_machine.from_json(saved)) {
      g_machine.resume(now());
      g_saved = g_machine.to_json();
    }
  }
  g_checkpoint_ms = now();
  if (g_engine == nullptr) g_engine = lv_timer_create(engine_cb, kEngineMs, nullptr);
}

void step_now() { engine(); }

const service::Machine& machine() { return g_machine; }

bool blocked(const std::string& node, const std::string& device) { return g_ready && g_machine.battery_blocked(node, device); }

bool is_open() { return g_screen != nullptr; }

const char* page_name() {
  if (g_screen == nullptr) return "closed";
  switch (g_page) {
    case Page::kHome: return "home";
    case Page::kStart: return "start";
    case Page::kSession: return "session";
    case Page::kAdmin: return "admin";
    case Page::kClosed: break;
  }
  return "closed";
}

bool press(const std::string& touch) {
  if (g_screen == nullptr) return false;
  for (const auto& [name, index] : g_named)
    if (name == touch && index < g_touch.size()) {
      const std::function<void()> action = g_touch[index];
      action();
      if (g_screen != nullptr && g_signature.empty()) build();   // the simulator has no wait between a touch and the next look
      return true;
    }
  return false;
}

void close() {
  if (g_screen == nullptr) return;
  if (g_timer != nullptr) lv_timer_delete(g_timer);
  g_timer = nullptr;
  if (g_previous != nullptr) lv_screen_load(g_previous);
  lv_obj_t* screen = g_screen;
  g_screen = nullptr;
  lv_obj_delete(screen);
  g_touch.clear();
  g_named.clear();
  g_page = Page::kClosed;
  wipe_typed();
  g_cancel_asked = false;
  g_banner.clear();
  g_message.clear();
  save_now();
}

void show(const std::string& asked, const std::string& banner) {
  if (!g_ready) return;
  if (g_screen != nullptr) close();
  g_language = 0;
  for (std::size_t i = 0; i < text::kLanguages.size(); ++i)
    if (text::kLanguages[i] == asked) g_language = i;
  g_banner = banner;
  g_message.clear();
  g_previous = lv_screen_active();
  g_screen = lv_obj_create(nullptr);
  lv_obj_remove_flag(g_screen, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(g_screen, lv_color_hex(kBack), 0);
  g_page = Page::kHome;
  build();
  lv_screen_load(g_screen);
  g_timer = lv_timer_create(ui_tick, kTickMs, nullptr);
}

}  // namespace armor::solarhmi::service_ui
