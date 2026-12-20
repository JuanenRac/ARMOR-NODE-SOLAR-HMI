// ARMOR-NODE-SOLAR-HMI - the view that reads the QR of a battery label with the front camera (LVGL 9, 1024 x 600). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "scan_ui.hpp"

#include <cstdint>
#include <utility>
#include <vector>

#include "lvgl.h"
#include "scan_model.hpp"
#include "screen_text.hpp"

LV_FONT_DECLARE(solar_font_latin_s)
LV_FONT_DECLARE(solar_font_latin_m)
LV_FONT_DECLARE(solar_font_ja_s)
LV_FONT_DECLARE(solar_font_ja_m)
LV_FONT_DECLARE(solar_font_zh_s)
LV_FONT_DECLARE(solar_font_zh_m)

namespace armor::solarhmi::scan_ui {
namespace {

constexpr std::uint32_t kBack = 0x0B1220, kPanel = 0x162033, kInk = 0xF1F5F9, kSoft = 0x9FB0C7, kAccent = 0x38BDF8, kWarn = 0xF59E0B, kAlarm = 0xEF4444, kAim = 0xFACC15;
// where things are: the picture on the left at its own size, the words and the buttons on the right
constexpr int kPictureX = 24, kPictureY = 64, kSideX = kPictureX + scan::kGreyWidth + 24, kSideW = 1024 - kSideX - 24;
constexpr int kAimSize = 300;
constexpr std::uint32_t kTickMs = 100;
enum Code : int { kCancel = 1, kAgain };

Context g_context;
std::size_t g_language = 0;
lv_obj_t* g_screen = nullptr;
lv_obj_t* g_previous = nullptr;
lv_timer_t* g_timer = nullptr;
lv_obj_t* g_image = nullptr;
lv_obj_t* g_left = nullptr;     // the seconds left
lv_obj_t* g_status = nullptr;   // what the view is doing
lv_obj_t* g_result = nullptr;   // what the last code was
scan::Session g_session;
scan::Stage g_built = scan::Stage::kClosed;   // the step the view was built for
std::vector<std::uint8_t> g_pixels;           // the picture shown, owned here
lv_image_dsc_t g_picture{};
std::uint32_t g_picture_number = 0;
int g_shown_left = -1;
std::string g_shown_result;
std::string g_custom;            // what `accept` said of the last code it did not take
std::int64_t g_now = 0;          // milliseconds since the view was first shown, from the tick of LVGL
std::uint32_t g_last_tick = 0;

void build();

std::string_view language() { return text::kLanguages[g_language]; }
std::string word(const char* key) { return std::string(text::word(key, language())); }
const lv_font_t* small_font() { return language() == "ja" ? &solar_font_ja_s : language() == "zh" ? &solar_font_zh_s : &solar_font_latin_s; }
const lv_font_t* normal_font() { return language() == "ja" ? &solar_font_ja_m : language() == "zh" ? &solar_font_zh_m : &solar_font_latin_m; }

std::int64_t now() {
  const std::uint32_t elapsed = lv_tick_elaps(g_last_tick);
  g_last_tick += elapsed;
  g_now += elapsed;
  return g_now;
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

// A text that wraps over several lines.
lv_obj_t* paragraph(lv_obj_t* parent, int x, int y, int width, const std::string& value, const lv_font_t* font, std::uint32_t colour) {
  lv_obj_t* object = label(parent, x, y, width, "", font, colour);
  lv_label_set_long_mode(object, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_height(object, LV_SIZE_CONTENT);
  lv_label_set_text(object, value.c_str());
  return object;
}

void on_press(lv_event_t* event);

lv_obj_t* button(int x, int y, int w, int h, const std::string& value, int code, std::uint32_t colour, std::uint32_t ink) {
  lv_obj_t* object = box(g_screen, x, y, w, h, colour);
  lv_obj_add_flag(object, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(object, on_press, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<std::intptr_t>(code)));
  lv_obj_set_style_bg_opa(object, LV_OPA_70, LV_STATE_PRESSED);
  label(object, 8, (h - lv_font_get_line_height(normal_font())) / 2, w - 16, value, normal_font(), ink, LV_TEXT_ALIGN_CENTER);
  return object;
}

const char* name_of(scan::Stage stage) {
  switch (stage) {
    case scan::Stage::kStarting: return "starting";
    case scan::Stage::kLooking: return "looking";
    case scan::Stage::kFound: return "found";
    case scan::Stage::kTimedOut: return "timed_out";
    case scan::Stage::kFailed: return "failed";
    case scan::Stage::kClosed: return "closed";
  }
  return "closed";
}

std::string status_text() {
  switch (g_session.stage()) {
    case scan::Stage::kStarting: return word("scan_starting");
    case scan::Stage::kLooking: return word("scan_aim");
    case scan::Stage::kTimedOut: return text::fill(word("scan_timeout"), std::to_string(scan::kTimeoutMs / 1000));
    case scan::Stage::kFailed: return word("scan_failed") + (g_session.reason().empty() ? std::string() : " (" + g_session.reason() + ")");
    default: return std::string();
  }
}

std::string result_text() {
  if (!g_custom.empty()) return g_custom;
  if (!g_session.told()) return std::string();
  const scan::Match& last = g_session.last();
  if (last.outcome == scan::Outcome::kUnknown) return text::fill(word("scan_unknown"), last.serial);
  if (last.outcome == scan::Outcome::kForeign) return word("scan_foreign");
  return std::string();
}

std::string left_text() {
  const int left = g_session.seconds_left(now());
  return left > 0 ? text::fill(word("scan_left"), std::to_string(left)) : std::string();
}

void stop_camera() {
  if (g_context.stop) g_context.stop();
}

void start_camera() {
  g_session.start(now());
  if (!g_context.start || !g_context.start()) g_session.camera_failed("busy");
}

// The newest picture of the camera, when there is one the view has not shown.
void take_picture() {
  if (g_image == nullptr || !g_context.picture || g_pixels.empty()) return;
  if (!g_context.picture(g_picture_number, g_pixels.data(), scan::kGreyWidth, scan::kGreyHeight)) return;
  lv_image_cache_drop(&g_picture);   // the same buffer, new points
  lv_obj_invalidate(g_image);
}

void leave_found(std::size_t battery, int module) {
  const std::function<void(std::size_t, int)> found = g_context.found;
  g_context.closed = nullptr;   // the view is left for a battery, not cancelled
  close();
  if (found) found(battery, module);
}

void leave_accepted() {
  const std::function<void()> accepted = g_context.accepted;
  g_context.closed = nullptr;   // the view is left for a code, not cancelled
  close();
  if (accepted) accepted();
}

void tick(lv_timer_t*) {
  if (g_screen == nullptr) return;
  if (g_session.camera_wanted()) {
    const std::string state = g_context.state ? g_context.state() : std::string("failed:no_camera");
    if (state == "running") g_session.camera_running();
    else if (state.rfind("failed:", 0) == 0) g_session.camera_failed(state.substr(7));
    else if (state == "off" && g_session.stage() == scan::Stage::kLooking) g_session.camera_failed("stopped");
  }
  if (g_session.camera_wanted()) take_picture();
  std::string read;
  bool took = false;
  while (g_session.camera_wanted() && g_context.text && g_context.text(read)) {
    if (g_context.accept) {
      const std::string why = g_context.accept(read);
      if (why.empty()) {
        took = true;
        break;
      }
      g_custom = why;
      continue;
    }
    g_session.read(read, g_context.batteries ? g_context.batteries() : std::vector<Battery>{}, now());
  }
  if (took) {
    g_session.close();   // nothing more happens here
    stop_camera();
    lv_async_call([](void*) { leave_accepted(); }, nullptr);
    return;
  }
  g_session.tick(now());
  if (!g_session.camera_wanted()) stop_camera();
  if (g_session.stage() == scan::Stage::kFound) {
    const scan::Match found = g_session.last();
    lv_async_call([](void* data) {
      const auto* target = static_cast<const scan::Match*>(data);
      leave_found(target->battery, target->module);
      delete target;
    }, new scan::Match(found));
    g_session.close();   // nothing more happens here
    return;
  }
  if (g_session.stage() != g_built) {
    build();
    return;
  }
  const int left = g_session.seconds_left(now());
  if (left != g_shown_left && g_left != nullptr) {
    g_shown_left = left;
    lv_label_set_text(g_left, left_text().c_str());
  }
  const std::string result = result_text();
  if (result != g_shown_result && g_result != nullptr) {
    g_shown_result = result;
    lv_label_set_text(g_result, result.c_str());
    lv_obj_set_style_text_color(g_result, lv_color_hex(g_session.last().outcome == scan::Outcome::kForeign ? kAlarm : kWarn), 0);
  }
}

void on_press(lv_event_t* event) {
  const int code = static_cast<int>(reinterpret_cast<std::intptr_t>(lv_event_get_user_data(event)));
  if (code == kCancel) {
    lv_async_call([](void*) {
      const std::function<void()> closed = g_context.closed;
      close();
      if (closed) closed();
    }, nullptr);
  } else if (code == kAgain) {
    lv_async_call([](void*) { again_now(); }, nullptr);
  }
}

void build() {
  if (g_screen == nullptr) return;
  lv_obj_clean(g_screen);
  g_image = g_left = g_status = g_result = nullptr;
  g_built = g_session.stage();
  label(g_screen, 24, 16, g_context.simulated ? 700 : 976, g_context.title.empty() ? word("scan_title") : g_context.title, normal_font(), kAccent);
  if (g_context.simulated) label(g_screen, 736, 20, 264, word("link_demo"), small_font(), kWarn, LV_TEXT_ALIGN_RIGHT);

  // the picture, with the lines to aim at its middle
  lv_obj_t* frame = box(g_screen, kPictureX, kPictureY, scan::kGreyWidth, scan::kGreyHeight, kPanel, 0);
  if (g_session.camera_wanted() && !g_pixels.empty()) {
    g_image = lv_image_create(frame);
    lv_obj_set_pos(g_image, 0, 0);
    lv_obj_set_size(g_image, scan::kGreyWidth, scan::kGreyHeight);
    lv_image_set_src(g_image, &g_picture);
    lv_obj_t* aim = box(g_image, (scan::kGreyWidth - kAimSize) / 2, (scan::kGreyHeight - kAimSize) / 2, kAimSize, kAimSize, kAim, 12);
    lv_obj_set_style_bg_opa(aim, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(aim, 4, 0);
    lv_obj_set_style_border_color(aim, lv_color_hex(kAim), 0);
  }

  // the words on the right
  const bool ended = g_session.stage() == scan::Stage::kTimedOut || g_session.stage() == scan::Stage::kFailed;
  g_status = paragraph(g_screen, kSideX, kPictureY, kSideW, status_text(), normal_font(), ended ? (g_session.stage() == scan::Stage::kFailed ? kAlarm : kWarn) : kInk);
  g_shown_left = g_session.seconds_left(now());
  g_left = label(g_screen, kSideX, kPictureY + 150, kSideW, left_text(), small_font(), kSoft);
  g_shown_result = result_text();
  g_result = paragraph(g_screen, kSideX, kPictureY + 190, kSideW, g_shown_result, small_font(), g_session.last().outcome == scan::Outcome::kForeign ? kAlarm : kWarn);
  if (ended) button(kSideX, 444, kSideW, 60, word("scan_again"), kAgain, kAccent, kBack);
  button(kSideX, 516, kSideW, 60, word("cancel"), kCancel, kPanel, kInk);
}

}  // namespace

const char* stage_name() { return g_screen == nullptr ? "closed" : name_of(g_session.stage()); }

void again_now() {
  if (g_screen == nullptr || !g_session.again(now())) return;
  start_camera();
  build();
}

void close() {
  if (g_screen == nullptr) return;
  g_session.close();
  stop_camera();
  if (g_timer != nullptr) lv_timer_delete(g_timer);
  g_timer = nullptr;
  if (g_previous != nullptr) lv_screen_load(g_previous);
  lv_obj_delete(g_screen);
  g_screen = nullptr;
  g_image = g_left = g_status = g_result = nullptr;
  lv_image_cache_drop(&g_picture);
  std::vector<std::uint8_t>().swap(g_pixels);   // the picture goes back to the heap
  g_picture = lv_image_dsc_t{};
  std::string().swap(g_shown_result);
  std::string().swap(g_custom);
  g_context = Context();
}

void show(Context context, const std::string& asked) {
  if (g_screen != nullptr) close();
  g_context = std::move(context);
  g_language = 0;
  for (std::size_t i = 0; i < text::kLanguages.size(); ++i)
    if (text::kLanguages[i] == asked) g_language = i;
  g_last_tick = lv_tick_get();
  g_pixels.assign(scan::kGreyBytes, 0x20);
  g_picture = lv_image_dsc_t{};
  g_picture.header.magic = LV_IMAGE_HEADER_MAGIC;
  g_picture.header.cf = LV_COLOR_FORMAT_L8;
  g_picture.header.w = scan::kGreyWidth;
  g_picture.header.h = scan::kGreyHeight;
  g_picture.header.stride = scan::kGreyWidth;
  g_picture.data_size = static_cast<std::uint32_t>(g_pixels.size());
  g_picture.data = g_pixels.data();
  g_picture_number = 0;
  g_custom.clear();
  g_previous = lv_screen_active();
  g_screen = lv_obj_create(nullptr);
  lv_obj_remove_flag(g_screen, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(g_screen, lv_color_hex(kBack), 0);
  start_camera();
  build();
  lv_screen_load(g_screen);
  g_timer = lv_timer_create(tick, kTickMs, nullptr);
}

}  // namespace armor::solarhmi::scan_ui
