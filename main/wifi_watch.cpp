// ARMOR-NODE-SOLAR-HMI - the backup Wi-Fi network (see wifi_watch.hpp; the rules are core/wifi_fallback.hpp's, tested on a computer). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include "wifi_watch.hpp"

#include <atomic>

#include "sdkconfig.h"

#if CONFIG_SOLAR_WIFI
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "solar_wifi.h"
#include "wifi_fallback.hpp"
#endif

namespace armor::solarhmi::wifiwatch {
namespace {
std::atomic<int> g_using{0};   // 0: no backup network, 1: the main one, 2: the backup one

#if CONFIG_SOLAR_WIFI
constexpr const char* TAG = "wifi-watch";
constexpr int kRoundMs = 2000;
PanelConfig g_config;   // written once, before the task starts

void join(wififallback::Network network) {
  const bool backup = network == wififallback::Network::kBackup;
  g_using.store(backup ? 2 : 1);
  // the fixed address belongs to the main network; the backup one takes what its router gives
  solar_wifi_fixed_t fixed{g_config.wifi_net.ip.c_str(), g_config.wifi_net.mask.c_str(), g_config.wifi_net.gateway.c_str(), g_config.wifi_net.dns.c_str()};
  const esp_err_t error = solar_wifi_change(backup ? g_config.ssid2.c_str() : g_config.ssid.c_str(), backup ? g_config.wifi_password2.c_str() : g_config.wifi_password.c_str(),
                                            !backup && fixed_usable(g_config.wifi_net) ? &fixed : nullptr);
  ESP_LOGW(TAG, "%s network: %s", backup ? "backup" : "main", esp_err_to_name(error));
}

void task(void*) {
  wififallback::Watch watch(true);
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(kRoundMs));
    char address[20];
    solar_wifi_address(address, sizeof address);
    const auto now = static_cast<std::uint64_t>(esp_timer_get_time() / 1000);
    wififallback::Action action = watch.look(now, address[0] != '\0');
    if (action == wififallback::Action::kLookForMain) {
      const int seen = solar_wifi_visible(g_config.ssid.c_str());
      action = watch.looked(static_cast<std::uint64_t>(esp_timer_get_time() / 1000), seen == 1);
    }
    if (action == wififallback::Action::kJoinMain) join(wififallback::Network::kMain);
    else if (action == wififallback::Action::kJoinBackup) join(wififallback::Network::kBackup);
  }
}
#endif
}  // namespace

void start(const PanelConfig& config) {
#if CONFIG_SOLAR_WIFI
  if (!config.wifi_on || config.ssid.empty() || config.ssid2.empty() || config.ssid2 == config.ssid) return;
  g_config = config;
  g_using.store(1);
  if (xTaskCreate(task, "wifi-watch", 4096, nullptr, 3, nullptr) != pdPASS) {
    ESP_LOGW(TAG, "no memory to watch the networks: the backup one is not used");
    g_using.store(0);
  }
#else
  (void)config;
#endif
}

const char* using_network() {
  const int now = g_using.load();
  return now == 0 ? "" : now == 1 ? "main" : "backup";
}

}  // namespace armor::solarhmi::wifiwatch
