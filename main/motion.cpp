// ARMOR-NODE-SOLAR-HMI - what moves on the pages (see motion.hpp).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "motion.hpp"

#include <cmath>
#include <cstdlib>
#include <vector>

namespace armor::solarhmi::motion {
namespace {

constexpr int kMarks = 4, kMaxPoints = 4, kMaxLines = 6, kRays = 8, kArrows = 4;
constexpr std::size_t kMaxPieces = 400;   // six banks of sixteen modules and their marks fit; what is beyond stands still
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
// A thing that moves on a page of batteries. `owner` says whether it is on the glass.
enum class Kind { kBar, kIcon, kHalo, kOrbit };
struct Piece {
  Kind kind = Kind::kHalo;
  lv_obj_t* owner = nullptr;
  lv_obj_t* parts[kArrows + 1] = {};
  int count = 0;
  int x = 0, y = 0, w = 0, h = 0;
  flow::Flow power;
  std::uint32_t period = 0;
  int shown = -1;
};

Line g_lines[kMaxLines];
int g_line_count = 0;
Sun g_sun;
bool g_has_sun = false;
std::vector<Piece> g_pieces;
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

const char* const kBatterySymbols[] = {LV_SYMBOL_BATTERY_EMPTY, LV_SYMBOL_BATTERY_1, LV_SYMBOL_BATTERY_2, LV_SYMBOL_BATTERY_3, LV_SYMBOL_BATTERY_FULL};

// A breath from `low` to `high` and back.
lv_opa_t breath(std::uint32_t now, std::uint32_t period, int low, int high) {
  const std::uint32_t half = period / 2 > 0 ? period / 2 : 1;
  const std::uint32_t at = now % (half * 2);
  const std::uint32_t up = at < half ? at : half * 2 - at;
  return static_cast<lv_opa_t>(low + (high - low) * static_cast<int>(up) / static_cast<int>(half));
}

// The marks of a bar and its gesture. `share` is where the clock is in the period.
void draw_bar(Piece& piece, double share) {
  const bool forward = piece.power.direction == flow::Direction::kForward;
  const int filled = piece.w;   // here w is the filled width
  const int step = piece.count > 0 ? filled / piece.count : 0;
  const int shift = static_cast<int>(share * filled);
  for (int i = 0; i < piece.count; ++i) {
    int at = (i * step + (forward ? shift : filled - shift)) % (filled > 0 ? filled : 1);
    if (at < 0) at += filled;
    lv_obj_set_x(piece.parts[i], piece.x + at);
  }
  lv_obj_t* gesture = piece.parts[kArrows];
  if (gesture == nullptr) return;
  const int room = piece.h;   // here h is the room beyond the charge (charging) or the charge itself (discharging)
  const int reach = room < 90 ? room : 90;
  const int grown = static_cast<int>(share * reach);
  if (forward) {   // a piece grows out of the charge into what is still empty, and fades as it gets there
    lv_obj_set_width(gesture, grown > 0 ? grown : 1);
  } else {   // the end of the charge comes loose and shrinks away
    lv_obj_set_x(gesture, piece.x + filled - reach + grown);
    lv_obj_set_width(gesture, reach - grown > 0 ? reach - grown : 1);
  }
  lv_obj_set_style_bg_opa(gesture, static_cast<lv_opa_t>(200 - static_cast<int>(share * 170)), 0);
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
  for (Piece& piece : g_pieces) {
    if (!lv_obj_is_visible(piece.owner)) continue;   // scrolled off the glass
    switch (piece.kind) {
      case Kind::kBar:
        draw_bar(piece, static_cast<double>(now % piece.power.period_ms) / piece.power.period_ms);
        break;
      case Kind::kIcon: {
        const int step = static_cast<int>((now / 450) % 5);
        const int symbol = piece.power.direction == flow::Direction::kForward ? step : 4 - step;
        if (symbol != piece.shown) {
          piece.shown = symbol;
          lv_label_set_text_static(piece.owner, kBatterySymbols[symbol]);
        }
        break;
      }
      case Kind::kHalo:
        lv_obj_set_style_bg_opa(piece.owner, breath(now, piece.period, 10, 90), 0);
        break;
      case Kind::kOrbit: {
        const int angle = static_cast<int>((now % piece.period) * 360 / piece.period);
        for (int dot_at = 0; dot_at < 2; ++dot_at) {
          const std::int16_t turn = static_cast<std::int16_t>((angle + dot_at * 180) % 360);
          lv_obj_set_pos(piece.parts[dot_at], piece.x + lv_trigo_cos(turn) * 7 / 32767, piece.y + lv_trigo_sin(turn) * 7 / 32767);
        }
        break;
      }
    }
  }
}

void need_timer() {
  if (g_timer == nullptr) g_timer = lv_timer_create(frame, kFrameMs, nullptr);
  lv_timer_resume(g_timer);
}

void keep(const Piece& piece) {
  if (g_pieces.size() >= kMaxPieces) return;
  g_pieces.push_back(piece);
  need_timer();
}

}  // namespace

void enable(bool on) { g_enabled = on; }
bool enabled() { return g_enabled; }

void reset() {
  g_line_count = 0;
  g_has_sun = false;
  g_pieces.clear();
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

void bar(lv_obj_t* parent, int x, int y, int w, int h, double percent, const flow::Flow& power, std::uint32_t idle_colour) {
  lv_obj_t* track = dot(parent, x, y, w, h, kStillColour);
  const int filled = percent < 0 ? 0 : static_cast<int>(w * (percent > 100 ? 100 : percent) / 100.0 + 0.5);
  const bool moves = flow::moving(power), forward = power.direction == flow::Direction::kForward;
  const std::uint32_t colour = !moves ? idle_colour : forward ? kChargeColour : kDischargeColour;
  if (filled > 0) dot(parent, x, y, filled < h ? h : filled, h, colour);
  if (!moves) return;
  Piece piece;
  piece.kind = Kind::kBar;
  piece.owner = track;
  piece.power = power;
  piece.x = x;
  piece.y = y;
  piece.w = filled;
  // arrows over the charge: as many as fit; on a thin bar, short light strokes instead of letters
  const int fit = filled / 48;
  piece.count = fit > kArrows ? kArrows : fit;
  const bool letters = h >= 16;
  for (int i = 0; i < piece.count; ++i) {
    const int at = x + i * filled / (piece.count > 0 ? piece.count : 1);
    if (letters) {
      lv_obj_t* arrow = lv_label_create(parent);
      lv_obj_set_style_text_font(arrow, &lv_font_montserrat_14, 0);
      lv_obj_set_style_text_color(arrow, lv_color_hex(0x07090C), 0);
      lv_label_set_text_static(arrow, forward ? LV_SYMBOL_RIGHT : LV_SYMBOL_LEFT);
      lv_obj_set_pos(arrow, at, y + (h - 16) / 2);
      piece.parts[i] = arrow;
    } else {
      piece.parts[i] = dot(parent, at, y + 2, 10, h - 4, 0xFFFFFF, LV_OPA_60);
    }
  }
  // the gesture: ahead of the charge while it grows, at its end while it drains
  piece.h = forward ? w - filled : filled;
  if (piece.h > 6) {
    piece.parts[kArrows] = dot(parent, x + (forward ? filled : filled - 6), y, 6, h, forward ? kChargeColour : 0xFFFFFF, LV_OPA_50);
    lv_obj_set_style_radius(piece.parts[kArrows], 3, 0);
  }
  if (!g_enabled) return;   // the arrows stand still and tell the way
  keep(piece);
}

void battery_icon(lv_obj_t* label, const flow::Flow& power) {
  if (!flow::moving(power)) return;
  lv_obj_set_style_text_color(label, lv_color_hex(power.direction == flow::Direction::kForward ? kChargeColour : kDischargeColour), 0);
  if (!g_enabled) return;
  Piece piece;
  piece.kind = Kind::kIcon;
  piece.owner = label;
  piece.power = power;
  keep(piece);
}

void halo(lv_obj_t* parent, int centre_x, int centre_y, int size, std::uint32_t colour, std::uint32_t period_ms) {
  if (!g_enabled || period_ms == 0) return;
  Piece piece;
  piece.kind = Kind::kHalo;
  piece.period = period_ms < 1000 ? 1000 : period_ms;   // never faster than the blink of an alarm
  piece.owner = dot(parent, centre_x - size / 2, centre_y - size / 2, size, size, colour, LV_OPA_20);
  keep(piece);
}

void thermometer(lv_obj_t* parent, int x, int y, double celsius, std::uint32_t colour, bool alarmed, bool fresh) {
  const double share = (celsius + 10.0) / 80.0;
  const int column = 4 + static_cast<int>(24 * (share < 0 ? 0 : share > 1 ? 1 : share));
  if (fresh) halo(parent, x + 6, y + 33, 24, colour, alarmed ? 1000 : 3200);
  dot(parent, x + 3, y, 6, 32, kStillColour);                 // the glass
  dot(parent, x + 4, y + 30 - column, 4, column + 2, colour);   // the column
  dot(parent, x, y + 27, 12, 12, colour);                       // the bulb
}

void balancing(lv_obj_t* parent, int x, int y, std::uint32_t colour, bool fresh) {
  Piece piece;
  piece.kind = Kind::kOrbit;
  piece.period = 1600;
  piece.x = x + 7;
  piece.y = y + 7;
  piece.owner = dot(parent, x, y, 20, 20, colour, LV_OPA_20);
  piece.parts[0] = dot(parent, x + 14, y + 7, 6, 6, colour);
  piece.parts[1] = dot(parent, x, y + 7, 6, 6, colour);
  if (g_enabled && fresh) keep(piece);
}

}  // namespace armor::solarhmi::motion
