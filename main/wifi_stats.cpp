// ARMOR-NODE-SOLAR-HMI - the sampling of the Wi-Fi link (see wifi_stats.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "wifi_stats.hpp"

#include <mutex>
#include <string>

#include "sdkconfig.h"

#if CONFIG_SOLAR_WIFI
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "crash_report.hpp"
#include "link.hpp"
#include "solar_wifi.h"
#include "wifi_smooth.hpp"
#endif

namespace armor::solarhmi::wifistats {
namespace {
std::mutex g_lock;
cover::Wifi g_last;   // under g_lock

#if CONFIG_SOLAR_WIFI
constexpr const char* TAG = "wifi-stats";
constexpr int kRoundMs = 3000;      // how often the radio is asked
constexpr int kLogEvery = 10;       // rounds between two lines of the log (half a minute)

bool g_heap_check = false;   // written once before the task starts

void task(void*) {
  cover::Smoother smoother;
  bool had_address = false, answered_told = false;
  std::int64_t address_s = 0;
  for (int round = 0;; ++round) {
    cover::Wifi next;
    char address[20];
    solar_wifi_address(address, sizeof address);
    next.address = address;
    solar_wifi_status_t status{};
    const esp_err_t joined = solar_wifi_status(&status);   // asks the radio: this is the task that waits for it
    next.reconnects = status.reconnects;
    next.last_reason = status.last_reason;
    // A reading that fails while the network still has its address is a failure of the question, not a cut (a cut takes the address away at once): the last good signal is kept for a
    // while and the signal is the mean of the last readings (core/wifi_smooth.hpp). The reason of each failure is in the log (solar_wifi.c).
    // The times of a start, in the log: the address comes (the line "joined" of solar-wifi is the moment before it), then the first answer of the server. A slow start shows here as the gap
    // between the two. When the address appears the reading link is asked for a turn at once instead of waiting out its pause.
    const std::int64_t up_s = esp_timer_get_time() / 1000000;
    if (!next.address.empty() && !had_address) {
      had_address = true;
      address_s = up_s;
      answered_told = false;
      ESP_LOGI(TAG, "timeline: address %s at %lld s after the start; asking the server now (%u turns had failed, last answer %lld s ago)", next.address.c_str(), static_cast<long long>(up_s), net::failed_turns(),
               static_cast<long long>(net::answer_age_s()));
      net::wake();
    } else if (next.address.empty() && had_address) {
      had_address = false;
      ESP_LOGI(TAG, "timeline: the address is gone at %lld s after the start (it had been there %lld s)", static_cast<long long>(up_s), static_cast<long long>(up_s - address_s));
    }
    if (had_address && !answered_told && net::answer_age_s() >= 0 && net::answer_age_s() <= up_s - address_s) {
      answered_told = true;
      ESP_LOGI(TAG, "timeline: the server answered %lld s after the address, after %u turns without answer", static_cast<long long>(up_s - address_s - net::answer_age_s()), net::failed_turns());
    }
    const cover::Smoothed steady = smoother.feed(static_cast<std::int64_t>(esp_timer_get_time() / 1000), !next.address.empty(), joined == ESP_OK, status.rssi);
    next.joined = steady.joined;
    next.rssi = steady.rssi;
    if (joined == ESP_OK) {
      next.channel = status.channel;
      next.ssid = status.ssid;
    } else if (steady.held) {   // the name and the channel are the ones of the last good round
      std::lock_guard<std::mutex> guard(g_lock);
      next.channel = g_last.channel;
      next.ssid = g_last.ssid;
    }
    {
      std::lock_guard<std::mutex> guard(g_lock);
      g_last = next;
    }
    if (round % kLogEvery == 0 || steady.held) ESP_LOGI(TAG, "%s%s", cover::log_line(next, net::answer_age_s(), net::failed_turns()).c_str(), steady.held ? " | signal not read this round: the last good one is kept" : "");
    // The memory next to the link: when the radio stalls it is the first thing to look at (the DMA largest block, the failed allocations and who made the first one are in solar-crash).
    if (round % kLogEvery == 0) {
      ESP_LOGI(TAG, "memory: %s", crash::memory_detail().c_str());
      if (g_heap_check) crash::heap_check();
    }
    vTaskDelay(pdMS_TO_TICKS(kRoundMs));
  }
}
#endif
}  // namespace

void start(bool wifi_on, bool heap_check) {
#if CONFIG_SOLAR_WIFI
  if (!wifi_on) return;
  g_heap_check = heap_check;
  if (heap_check) ESP_LOGW(TAG, "diag.heap is on: the whole heap is walked with every memory line (a diagnostic; it costs CPU and stops the other tasks a moment)");
  if (xTaskCreate(task, "wifi-stats", 4096, nullptr, 2, nullptr) != pdPASS) ESP_LOGW(TAG, "no memory to sample the Wi-Fi link: the coverage icon stays empty");
#else
  (void)wifi_on;
  (void)heap_check;
#endif
}

cover::Wifi now() {
  std::lock_guard<std::mutex> guard(g_lock);
  return g_last;
}

}  // namespace armor::solarhmi::wifistats
