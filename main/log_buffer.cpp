// ARMOR-NODE-SOLAR-HMI - the last kilobytes of the log (see log_buffer.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "log_buffer.hpp"

#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <new>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "log_ring.hpp"

namespace armor::solarhmi::logbuf {
namespace {

using Kept = logring::Ring<16 * 1024>;
constexpr std::size_t kAnswer = 8 * 1024;

Kept* g_ring = nullptr;
vprintf_like_t g_previous = nullptr;
std::mutex g_lock;
char g_line[256];   // one for every task, so that none pays for it on its stack; under g_lock

int hook(const char* format, va_list args) {
  va_list copy;
  va_copy(copy, args);
  if (g_lock.try_lock()) {   // a task never waits to log: the line that finds the buffer taken only goes to the console
    const int written = std::vsnprintf(g_line, sizeof g_line, format, copy);
    if (written > 0) {
      std::size_t length = static_cast<std::size_t>(written);
      if (length >= sizeof g_line) {
        length = sizeof g_line - 1;
        g_line[length - 1] = '\n';
      }
      g_ring->append(g_line, length);
    }
    g_lock.unlock();
  }
  va_end(copy);
  return g_previous != nullptr ? g_previous(format, args) : std::vprintf(format, args);
}

}  // namespace

void start() {
  if (g_ring != nullptr) return;
  void* memory = heap_caps_malloc(sizeof(Kept), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (memory == nullptr) return;
  g_ring = new (memory) Kept();
  g_previous = esp_log_set_vprintf(&hook);
}

std::string read(std::uint32_t from, std::uint32_t& next) {
  next = from;
  if (g_ring == nullptr) return {};
  std::string text;
  {
    std::lock_guard<std::mutex> guard(g_lock);
    text = g_ring->read(from, next, kAnswer);
  }
  return logring::without_passwords(std::move(text));
}

std::string read_all() {
  if (g_ring == nullptr) return {};
  std::uint32_t next = 0;
  std::string text;
  {
    std::lock_guard<std::mutex> guard(g_lock);
    text = g_ring->read(0, next, sizeof(Kept));
  }
  return logring::without_passwords(std::move(text));
}

}  // namespace armor::solarhmi::logbuf
