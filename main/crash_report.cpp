// ARMOR-NODE-SOLAR-HMI - the core dump partition at start (see crash_report.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "crash_report.hpp"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>

#include "crash_store.hpp"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#include "esp_core_dump.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#if CONFIG_SOLAR_WIFI
#include "solar_wifi.h"
#endif

namespace armor::solarhmi::crash {
namespace {

constexpr const char* TAG = "solar-crash";

RTC_NOINIT_ATTR RunRecord g_kept;   // kept over a restart or a crash, not over a power cut
constexpr std::uint32_t kStuckMark = 0x5C2EE57Cu;
RTC_NOINIT_ATTR std::uint32_t g_stuck_mark;
std::atomic<std::uint32_t> g_failed{0}, g_failed_bytes{0}, g_failed_caps{0};
std::atomic<const char*> g_failed_where{nullptr};
std::string g_last_end;

// The first failure is kept whole (who asked, how much, from where, how long after the start): it says what began the shortage, the later ones only count.
struct FirstFailure {
  std::atomic<bool> ready{false};
  std::uint32_t bytes = 0, caps = 0, free_dma = 0, largest_dma = 0, uptime_s = 0;
  const char* where = nullptr;
  char task[16] = {0};
};
FirstFailure g_first;

// Called by the allocator itself: it only counts, the log line is written later.
void on_failed(std::size_t size, std::uint32_t caps, const char* where) {
  if (g_failed.fetch_add(1) == 0) {
    g_first.bytes = static_cast<std::uint32_t>(size);
    g_first.caps = caps;
    g_first.where = where;
    g_first.uptime_s = static_cast<std::uint32_t>(esp_timer_get_time() / 1000000);
    g_first.free_dma = static_cast<std::uint32_t>(heap_caps_get_free_size(MALLOC_CAP_DMA));
    g_first.largest_dma = static_cast<std::uint32_t>(heap_caps_get_largest_free_block(MALLOC_CAP_DMA));
    if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) {
      const char* name = pcTaskGetName(nullptr);
      if (name != nullptr) std::snprintf(g_first.task, sizeof g_first.task, "%s", name);
    }
    g_first.ready.store(true);
  }
  g_failed_bytes.store(static_cast<std::uint32_t>(size));
  g_failed_caps.store(caps);
  g_failed_where.store(where);
}

// "" for an end somebody asked for (power, restart).
const char* bad_end(esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_PANIC: return "crash";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_BROWNOUT: return "low supply";
    default: return "";
  }
}

void previous_run() {
  const esp_reset_reason_t reason = esp_reset_reason();
  const std::string how = bad_end(reason);
  bool radio = false;
#if CONFIG_SOLAR_WIFI
  radio = solar_wifi_link_failed_before() != 0;
#endif
  if (reason != ESP_RST_POWERON && holds(g_kept)) ESP_LOGW(TAG, "the run before (reset reason %d %s): %s", static_cast<int>(reason), how.c_str(), run_text(g_kept).c_str());
  if (radio) {
    ESP_LOGE(TAG, "the run before restarted itself because the SDIO link to the ESP32-C6 failed");
    g_last_end = "Wi-Fi radio link";
  } else {
    g_last_end = how;
  }
  if (reason != ESP_RST_POWERON && g_stuck_mark == kStuckMark) {
    ESP_LOGE(TAG, "the run before restarted itself because the screen stopped being drawn");
    g_last_end = "screen stuck";
  }
  g_stuck_mark = 0;
  g_kept = RunRecord{};
  heap_caps_register_failed_alloc_callback(&on_failed);
}

}  // namespace

void watch(unsigned uptime_s) {
  static std::uint32_t told = 0;
  RunRecord now{};
  now.uptime_s = uptime_s;
  now.internal_free = static_cast<std::uint32_t>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  now.internal_least = static_cast<std::uint32_t>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
  now.dma_largest = static_cast<std::uint32_t>(heap_caps_get_largest_free_block(MALLOC_CAP_DMA));
  now.failed = g_failed.load();
  now.failed_bytes = g_failed_bytes.load();
  seal(now);
  g_kept = now;
  static bool first_told = false;
  if (!first_told && g_first.ready.load()) {
    first_told = true;
    ESP_LOGW(TAG, "memory: the FIRST failed allocation, %u s after the start: %u bytes, caps 0x%x, asked in task '%s', by %s; the DMA memory then had %u KB free, largest block %u KB",
             static_cast<unsigned>(g_first.uptime_s), static_cast<unsigned>(g_first.bytes), static_cast<unsigned>(g_first.caps), g_first.task[0] != '\0' ? g_first.task : "?",
             g_first.where != nullptr ? g_first.where : "?", static_cast<unsigned>(g_first.free_dma >> 10), static_cast<unsigned>(g_first.largest_dma >> 10));
  }
  if (now.failed != told) {
    const char* where = g_failed_where.load();
    ESP_LOGW(TAG, "memory: %u allocations failed since the start (%u new), the last of %u bytes, caps 0x%x, in %s", static_cast<unsigned>(now.failed), static_cast<unsigned>(now.failed - told),
             static_cast<unsigned>(now.failed_bytes), static_cast<unsigned>(g_failed_caps.load()), where != nullptr ? where : "?");
    told = now.failed;
  }
}

std::string memory_line() {
  char text[128];
  std::snprintf(text, sizeof text, "DMA free %u KB, largest %u KB, least internal %u KB, failed %u", static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_DMA) >> 10),
                static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_DMA) >> 10), static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) >> 10),
                static_cast<unsigned>(g_failed.load()));
  return text;
}

std::string memory_detail() {
  char text[200];
  std::snprintf(text, sizeof text, "internal free %u KB (largest %u KB), DMA free %u KB (largest %u KB), external free %u KB (largest %u KB), least internal %u KB, failed %u",
                static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) >> 10), static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) >> 10),
                static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_DMA) >> 10), static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_DMA) >> 10),
                static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) >> 10), static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) >> 10),
                static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) >> 10), static_cast<unsigned>(g_failed.load()));
  return text;
}

bool heap_check() {
  // true = print the first corrupt block (its address, size and the check that failed) to the console
  const bool whole = heap_caps_check_integrity_all(true);
  if (!whole) ESP_LOGE(TAG, "heap: a heap block is CORRUPT (see the lines above for its address and size); %s", memory_detail().c_str());
  return whole;
}

std::string last_end() { return g_last_end; }

void screen_stuck() {
  g_stuck_mark = kStuckMark;
  ESP_LOGE(TAG, "the screen has not been drawn for two minutes: restarting");
  std::abort();
}

void report_at_start() {
  previous_run();
  const esp_partition_t* part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_COREDUMP, nullptr);
  if (part == nullptr) return;
  std::uint32_t first = 0;
  if (esp_partition_read(part, 0, &first, sizeof first) != ESP_OK) return;
  const bool checks_out = first != 0xFFFFFFFFu && first != 0 && first <= part->size && esp_core_dump_image_check() == ESP_OK;
  switch (found(first, part->size, checks_out)) {
    case Found::kNothing:
      ESP_LOGI(TAG, "no core dump is kept");
      break;
    case Found::kDump: {
      char reason[200] = {0};
#if CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH && CONFIG_ESP_COREDUMP_DATA_FORMAT_ELF
      if (esp_core_dump_get_panic_reason(reason, sizeof reason) != ESP_OK) reason[0] = '\0';
#endif
      ESP_LOGW(TAG, "a core dump of a crash is kept (%u bytes at 0x%x)%s%s", static_cast<unsigned>(first), static_cast<unsigned>(part->address), reason[0] != '\0' ? ": " : "", reason);
#if CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH && CONFIG_ESP_COREDUMP_DATA_FORMAT_ELF
      {
        const std::unique_ptr<esp_core_dump_summary_t> summary(new esp_core_dump_summary_t());
        if (esp_core_dump_get_summary(summary.get()) == ESP_OK) ESP_LOGW(TAG, "the kept crash was in the task '%s' at 0x%08x", summary->exc_task, static_cast<unsigned>(summary->exc_pc));
      }
#endif
      break;
    }
    case Found::kRubbish: {
      const esp_err_t erased = esp_partition_erase_range(part, 0, part->size);
      ESP_LOGW(TAG, "the core dump partition held other data (it starts with 0x%08x): erased (%s), so that the next crash can be read", static_cast<unsigned>(first), esp_err_to_name(erased));
      break;
    }
  }
}

}  // namespace armor::solarhmi::crash
