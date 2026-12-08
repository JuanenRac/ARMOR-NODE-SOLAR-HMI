// ARMOR-NODE-SOLAR-HMI - where the moving marks of a page sit next to the words and the marks that stand still, so that a test can tell when one is drawn over another.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
// A moving mark that is drawn over a text or an icon hides it while it moves (the two dots that go round while a bank balances were drawn over the maker of the bank). The
// places below are the ones main/ui.cpp uses; tests/test_screen_layout.cpp checks that no moving mark overlaps anything it is not meant to light from behind.
#pragma once
#include <array>
#include <cstddef>
#include <string_view>

namespace armor::solarhmi::layout {

struct Rect {
  const char* name;
  int x, y, w, h;
  bool moving;     // it moves (an orbit, a halo)
  const char* glows_behind = nullptr;   // a moving mark may sit behind this one only (a halo lighting a mark from behind, drawn first)
};

inline bool overlap(const Rect& a, const Rect& b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }

// The head of a battery bank (page Batteries): the card is 1000 x 254.
constexpr int kBankOrbitX = 602, kBankOrbitY = 46;          // the two dots that go round while it balances: 20 x 20
constexpr int kBankHaloX = 652, kBankHaloY = 58, kBankHaloSize = 36;   // the glow of its level, by its centre
constexpr int kBankMakerW = 500;                            // the maker and model under the name, from x 92
inline constexpr std::array<Rect, 6> kBankHead = {{
    {"badge", 18, 14, 56, 56, false},
    {"name", 92, 12, 520, 30, false},
    {"maker", 92, 44, kBankMakerW, 24, false},
    {"orbit", kBankOrbitX, kBankOrbitY, 20, 20, true},
    {"halo", kBankHaloX - kBankHaloSize / 2, kBankHaloY - kBankHaloSize / 2, kBankHaloSize, kBankHaloSize, true, "mark"},
    {"mark", 640, 46, 170, 30, false},
}};

// The card of an inverter in the summary: 1000 x 100.
constexpr int kInverterActivityX = 282, kInverterActivityY = 11;
inline constexpr std::array<Rect, 5> kInverterCard = {{
    {"name", 14, 10, 260, 26, false},
    {"orbit", kInverterActivityX, kInverterActivityY, 20, 20, true},
    {"halo", kInverterActivityX + 10 - 15, kInverterActivityY + 10 - 15, 30, 30, true},
    {"mode", 314, 5, 380, 32, false},
    {"supply", 704, 10, 232, 26, false},
}};

// The names of the moving marks that overlap something they are not meant to glow behind, empty when the page is right.
template <std::size_t N>
inline std::array<const char*, 2 * N> overlaps(const std::array<Rect, N>& page, std::size_t& found) {
  std::array<const char*, 2 * N> out{};
  found = 0;
  for (const Rect& a : page) {
    if (!a.moving) continue;
    for (const Rect& b : page) {
      if (&a == &b || b.moving) continue;
      const bool allowed = a.glows_behind != nullptr && std::string_view(b.name) == a.glows_behind;
      if (!allowed && overlap(a, b) && found + 1 < out.size()) { out[found++] = a.name; out[found++] = b.name; }
    }
  }
  return out;
}

}  // namespace armor::solarhmi::layout
