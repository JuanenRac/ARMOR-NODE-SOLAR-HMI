// ARMOR-NODE-SOLAR-HMI - the backup Wi-Fi network (see wifi_watch.hpp; the rules are core/wifi_fallback.hpp's, tested on a computer). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "wifi_watch.hpp"

#include <atomic>

#include "sdkconfig.h"
#include "wifi_fallback.hpp"

#if CONFIG_SOLAR_WIFI
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "solar_wifi.h"
#endif

namespace armor::solarhmi::wifiwatch {
namespace {
std::atomic<int> g_using{0};   // 0: no backup network, 1: the main one, 2: the backup one
std::atomic<int> g_wanted{0};  // the choice of a person as wififallback::Prefer: 0 auto, 1 main, 2 backup
std::atomic<bool> g_asked{false};   // a choice that the task has not taken yet
std::atomic<bool> g_rejoin{false};  // the refresh icon was touched: a radio that is not joined asks for its network again

#if CONFIG_SOLAR_WIFI
constexpr const char* TAG = "wifi-watch";
constexpr int kRoundMs = 2000;
PanelConfig g_config;   // written once, before the task starts
bool g_has_backup = false;   // written once, before the task starts

void join(wififallback::Network network) {
  const bool backup = network == wififallback::Network::kBackup;
  if (g_has_backup) g_using.store(backup ? 2 : 1);
  // the fixed address belongs to the main network; the backup one takes what its router gives
  solar_wifi_fixed_t fixed{g_config.wifi_net.ip.c_str(), g_config.wifi_net.mask.c_str(), g_config.wifi_net.gateway.c_str(), g_config.wifi_net.dns.c_str()};
  const esp_err_t error = solar_wifi_change(backup ? g_config.ssid2.c_str() : g_config.ssid.c_str(), backup ? g_config.wifi_password2.c_str() : g_config.wifi_password.c_str(),
                                            !backup && fixed_usable(g_config.wifi_net) ? &fixed : nullptr);
  ESP_LOGW(TAG, "%s network: %s", backup ? "backup" : "main", esp_err_to_name(error));
}

void task(void*) {
  wififallback::Watch watch(g_has_backup);   // without a backup network it only answers the refresh icon
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(kRoundMs));
    const auto now = static_cast<std::uint64_t>(esp_timer_get_time() / 1000);
    if (g_rejoin.exchange(false)) {   // a touch on the refresh icon: a network that is not joined is asked for again now (one that is joined is left alone)
      char address[20];
      solar_wifi_address(address, sizeof address);
      if (address[0] == '\0') {
        watch.asked_again(now);
        join(g_has_backup && g_using.load() == 2 ? wififallback::Network::kBackup : wififallback::Network::kMain);
      }
    }
    wififallback::Action action = wififallback::Action::kNone;
    if (g_asked.exchange(false)) action = watch.set_prefer(now, static_cast<wififallback::Prefer>(g_wanted.load()));   // a choice of a person: the chosen network at once
    if (action == wififallback::Action::kNone) {
      char address[20];
      solar_wifi_address(address, sizeof address);
      action = watch.look(now, address[0] != '\0');
    }
    if (action == wififallback::Action::kLookForMain || action == wififallback::Action::kLookForBackup) {   // the home network is looked for without leaving the one the screen is on
      const bool backup = action == wififallback::Action::kLookForBackup;
      const int seen = solar_wifi_visible(backup ? g_config.ssid2.c_str() : g_config.ssid.c_str());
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
  if (!config.wifi_on || config.ssid.empty()) return;
  g_config = config;
  g_has_backup = !config.ssid2.empty() && config.ssid2 != config.ssid;
  if (g_has_backup) {
    set_prefer(config.wifi_prefer);   // the choice the settings were saved with is taken by the task in its first round
    g_using.store(1);
  }
  if (xTaskCreate(task, "wifi-watch", 4096, nullptr, 3, nullptr) != pdPASS) {
    ESP_LOGW(TAG, "no memory to watch the networks: the backup one is not used, and the refresh icon does not ask the radio again");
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

void rejoin() { g_rejoin.store(true); }

void set_prefer(const std::string& text) {
  wififallback::Prefer prefer = wififallback::Prefer::kAuto;
  if (!wififallback::read_prefer(text, prefer)) return;
  const int next = static_cast<int>(prefer);
  if (g_wanted.exchange(next) == next) return;   // the settings are saved for other reasons too: only a change of the choice moves the radio
  g_asked.store(true);
  // what the screen says follows the touch at once; the task makes it true within two seconds
  if (g_using.load() != 0 && prefer != wififallback::Prefer::kAuto) g_using.store(prefer == wififallback::Prefer::kBackup ? 2 : 1);
}

}  // namespace armor::solarhmi::wifiwatch
