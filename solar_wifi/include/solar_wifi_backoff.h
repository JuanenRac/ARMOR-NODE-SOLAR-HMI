// ARMOR-NODE-SOLAR-HMI - how long the radio waits before it asks for the network again after a cut: at once at the first cut, then 1, 2, 4 and 8 seconds and at most 15, so that a
// network that is not there is not asked for dozens of times a second. Plain C and no ESP-IDF, so that a computer can test it (tests/test_wifi_backoff.cpp).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <stdint.h>

// `failures`: cuts in a row since the radio last held an address.
static inline uint32_t solar_wifi_retry_delay_ms(uint32_t failures) {
  if (failures <= 1) return 250;
  uint32_t shift = failures - 2;
  if (shift > 4) shift = 4;
  const uint32_t delay = 1000u << shift;
  return delay > 15000u ? 15000u : delay;
}
