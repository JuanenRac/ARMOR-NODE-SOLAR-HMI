// ARMOR-NODE-SOLAR-HMI - the sampling of the Wi-Fi link (see wifi_stats.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include "wifi_stats.hpp"

#include <mutex>
#include <string>

#include "sdkconfig.h"

#if CONFIG_SOLAR_WIFI
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "link.hpp"
#include "solar_wifi.h"
#endif

namespace armor::solarhmi::wifistats {
namespace {
std::mutex g_lock;
cover::Wifi g_last;   // under g_lock

#if CONFIG_SOLAR_WIFI
constexpr const char* TAG = "wifi-stats";
constexpr int kRoundMs = 3000;      // how often the radio is asked
constexpr int kLogEvery = 10;       // rounds between two lines of the log (half a minute)

void task(void*) {
  for (int round = 0;; ++round) {
    cover::Wifi next;
    char address[20];
    solar_wifi_address(address, sizeof address);
    next.address = address;
    solar_wifi_status_t status{};
    const esp_err_t joined = solar_wifi_status(&status);   // asks the radio: this is the task that waits for it
    next.reconnects = status.reconnects;
    next.last_reason = status.last_reason;
    if (joined == ESP_OK) {
      next.joined = !next.address.empty();
      next.rssi = status.rssi;
      next.channel = status.channel;
      next.ssid = status.ssid;
    }
    {
      std::lock_guard<std::mutex> guard(g_lock);
      g_last = next;
    }
    if (round % kLogEvery == 0) ESP_LOGI(TAG, "%s", cover::log_line(next, net::answer_age_s(), net::failed_turns()).c_str());
    vTaskDelay(pdMS_TO_TICKS(kRoundMs));
  }
}
#endif
}  // namespace

void start(bool wifi_on) {
#if CONFIG_SOLAR_WIFI
  if (!wifi_on) return;
  if (xTaskCreate(task, "wifi-stats", 4096, nullptr, 2, nullptr) != pdPASS) ESP_LOGW(TAG, "no memory to sample the Wi-Fi link: the coverage icon stays empty");
#else
  (void)wifi_on;
#endif
}

cover::Wifi now() {
  std::lock_guard<std::mutex> guard(g_lock);
  return g_last;
}

}  // namespace armor::solarhmi::wifistats
