// ARMOR-NODE-SOLAR-HMI - what moves on the pages (see motion.hpp).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include "motion.hpp"

#include <cmath>
#include <cstdlib>

namespace armor::solarhmi::motion {
namespace {

constexpr int kMarks = 4, kMaxPoints = 4, kMaxLines = 6, kRays = 8, kMaxShimmers = 2;
constexpr std::uint32_t kFrameMs = 40;      // 25 pictures a second
constexpr std::uint32_t kSunTurnMs = 16000;
constexpr std::uint32_t kStillColour = 0x2B3A55;

struct Line {
  Spot points[kMaxPoints];
  int count = 0;
  flow::Flow power;
  lv_obj_t* marks[kMarks] = {};
};
struct Sun {
  lv_obj_t* rays[kRays] = {};
  int centre = 0, radius = 0;
};
struct Shimmer {
  lv_obj_t* light = nullptr;
  int x = 0, y = 0, run = 0;
  flow::Flow power;
};

Line g_lines[kMaxLines];
int g_line_count = 0;
Sun g_sun;
bool g_has_sun = false;
Shimmer g_shimmers[kMaxShimmers];
int g_shimmer_count = 0;
bool g_enabled = true, g_paused = false;
lv_timer_t* g_timer = nullptr;

lv_obj_t* dot(lv_obj_t* parent, int x, int y, int w, int h, std::uint32_t colour, lv_opa_t opa = LV_OPA_COVER) {
  lv_obj_t* object = lv_obj_create(parent);
  lv_obj_remove_style_all(object);
  lv_obj_set_pos(object, x, y);
  lv_obj_set_size(object, w, h);
  lv_obj_set_style_radius(object, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(object, lv_color_hex(colour), 0);
  lv_obj_set_style_bg_opa(object, opa, 0);
  lv_obj_remove_flag(object, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
  return object;
}

int length_of(const Spot& a, const Spot& b) { return std::abs(b.x - a.x) + std::abs(b.y - a.y); }   // the pieces are level or upright

Spot along(const Line& line, double share) {
  int total = 0;
  for (int i = 0; i + 1 < line.count; ++i) total += length_of(line.points[i], line.points[i + 1]);
  int left = static_cast<int>(share * total);
  for (int i = 0; i + 1 < line.count; ++i) {
    const Spot a = line.points[i], b = line.points[i + 1];
    const int piece = length_of(a, b);
    if (left <= piece && piece > 0) return {a.x + (b.x - a.x) * left / piece, a.y + (b.y - a.y) * left / piece};
    left -= piece;
  }
  return line.points[line.count - 1];
}

void place_ray(int index, int turn) {
  const int angle = (index * 360 / kRays + turn) % 360;
  const int x = g_sun.centre + lv_trigo_cos(static_cast<std::int16_t>(angle)) * g_sun.radius / 32767;
  const int y = g_sun.centre + lv_trigo_sin(static_cast<std::int16_t>(angle)) * g_sun.radius / 32767;
  lv_obj_set_pos(g_sun.rays[index], x - 2, y - 2);
}

void frame(lv_timer_t*) {
  if (g_paused || !g_enabled) return;
  const std::uint32_t now = lv_tick_get();
  for (int i = 0; i < g_line_count; ++i) {
    const Line& line = g_lines[i];
    if (!flow::moving(line.power)) continue;
    for (int mark = 0; mark < kMarks; ++mark) {
      const Spot spot = along(line, flow::phase(line.power, now, mark, kMarks));
      lv_obj_set_pos(line.marks[mark], spot.x - 5, spot.y - 5);
    }
  }
  if (g_has_sun)
    for (int ray = 0; ray < kRays; ++ray) place_ray(ray, static_cast<int>((now % kSunTurnMs) * 360 / kSunTurnMs));
  for (int i = 0; i < g_shimmer_count; ++i) {
    const Shimmer& shimmer = g_shimmers[i];
    const double at = flow::phase(shimmer.power, now, 0, 1);
    lv_obj_set_pos(shimmer.light, shimmer.x + static_cast<int>(at * shimmer.run), shimmer.y);
  }
}

void need_timer() {
  if (g_timer == nullptr) g_timer = lv_timer_create(frame, kFrameMs, nullptr);
  lv_timer_resume(g_timer);
}

}  // namespace

void enable(bool on) { g_enabled = on; }
bool enabled() { return g_enabled; }

void reset() {
  g_line_count = 0;
  g_has_sun = false;
  g_shimmer_count = 0;
  if (g_timer != nullptr) lv_timer_pause(g_timer);
}

void pause(bool paused) { g_paused = paused; }

void line(lv_obj_t* parent, const Spot* points, int count, const flow::Flow& power, std::uint32_t colour) {
  if (count < 2 || count > kMaxPoints || g_line_count >= kMaxLines) return;
  const bool on = flow::moving(power);
  for (int i = 0; i + 1 < count; ++i) {   // the track: level or upright pieces
    const Spot a = points[i], b = points[i + 1];
    dot(parent, (a.x < b.x ? a.x : b.x) - 2, (a.y < b.y ? a.y : b.y) - 2, std::abs(b.x - a.x) + 4, std::abs(b.y - a.y) + 4, on ? colour : kStillColour, on ? LV_OPA_30 : LV_OPA_COVER);
  }
  if (!on) return;
  Line& line = g_lines[g_line_count];
  line.count = count;
  line.power = power;
  for (int i = 0; i < count; ++i) line.points[i] = points[i];
  if (!g_enabled) {   // standing still: one arrow in the middle says which way
    const Spot middle = along(line, 0.5), ahead = along(line, power.direction == flow::Direction::kForward ? 0.55 : 0.45);
    lv_obj_t* arrow = lv_label_create(parent);
    lv_obj_set_style_text_font(arrow, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(arrow, lv_color_hex(colour), 0);
    lv_label_set_text(arrow, ahead.x > middle.x ? LV_SYMBOL_RIGHT : ahead.x < middle.x ? LV_SYMBOL_LEFT : ahead.y > middle.y ? LV_SYMBOL_DOWN : LV_SYMBOL_UP);
    lv_obj_set_pos(arrow, middle.x - 9, middle.y - 13);
    return;
  }
  const std::uint32_t now = lv_tick_get();
  for (int mark = 0; mark < kMarks; ++mark) {
    const Spot spot = along(line, flow::phase(power, now, mark, kMarks));
    line.marks[mark] = dot(parent, spot.x - 5, spot.y - 5, 10, 10, colour);
  }
  ++g_line_count;
  need_timer();
}

void sun(lv_obj_t* parent, int x, int y, int size, std::uint32_t colour, bool producing) {
  lv_obj_t* back = dot(parent, x, y, size, size, colour, LV_OPA_20);
  dot(back, size / 2 - size / 6, size / 2 - size / 6, size / 3, size / 3, colour);
  Sun sun;
  sun.centre = size / 2;
  sun.radius = size * 5 / 16;
  for (int ray = 0; ray < kRays; ++ray) sun.rays[ray] = dot(back, 0, 0, 5, 5, colour, producing ? LV_OPA_COVER : LV_OPA_50);
  const Sun kept = g_sun;
  g_sun = sun;
  const std::uint32_t now = lv_tick_get();
  for (int ray = 0; ray < kRays; ++ray) place_ray(ray, producing && g_enabled ? static_cast<int>((now % kSunTurnMs) * 360 / kSunTurnMs) : 0);
  if (producing && g_enabled) {
    g_has_sun = true;
    need_timer();
  } else {
    g_sun = kept;
  }
}

void shimmer(lv_obj_t* parent, int x, int y, int w, int h, double percent, const flow::Flow& power) {
  if (!g_enabled || !flow::moving(power) || g_shimmer_count >= kMaxShimmers) return;
  const int filled = static_cast<int>(w * (percent < 0 ? 0 : percent > 100 ? 100 : percent) / 100.0);
  const int width = 36;
  if (filled <= width) return;
  Shimmer& shimmer = g_shimmers[g_shimmer_count++];
  shimmer.x = x;
  shimmer.y = y;
  shimmer.run = filled - width;
  shimmer.power = power;
  shimmer.light = dot(parent, x, y, width, h, 0xFFFFFF, LV_OPA_40);
  need_timer();
}

}  // namespace armor::solarhmi::motion
