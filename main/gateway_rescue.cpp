// ARMOR-NODE-SOLAR-HMI - opens a temporary rescue Wi-Fi network when a fixed address leaves the screen with no gateway. The rules are core/gateway_rescue.hpp's, tested on a computer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The networks of the screen are the files of the cable and of the radio; this file only adds an access point beside them for as long as the gateway is silent, and takes it away again.
// The password is made up at each opening and only kept in memory: it is shown on the board check page and written on the serial console. Nothing here has run on a board.
#include "gateway_rescue.hpp"

#include <atomic>
#include <mutex>

extern "C" {
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_netif_net_stack.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lwip/etharp.h"
#include "lwip/netif.h"
#include "ping/ping_sock.h"
#include "sdkconfig.h"
}
#if CONFIG_SOLAR_WIFI
#include "solar_wifi.h"   // the radio component exists only in the images with Wi-Fi
#endif

#include "core/gateway_rescue.hpp"

namespace armor::solarhmi::rescue {
namespace {
constexpr char kTag[] = "solar-rescue";

Config g_config;   // written before the task starts, read only afterwards
std::mutex g_lock;
std::string g_status;   // "" or "NAME / PASSWORD"

std::uint64_t now_ms() { return static_cast<std::uint64_t>(esp_timer_get_time()) / 1000ULL; }

struct PingRound {
  SemaphoreHandle_t done;
  uint32_t replies;
};

void on_ping_end(esp_ping_handle_t handle, void* argument) {
  auto* round = static_cast<PingRound*>(argument);
  esp_ping_get_profile(handle, ESP_PING_PROF_REPLY, &round->replies, sizeof(round->replies));
  xSemaphoreGive(round->done);
}

// True when at least one of three pings to the gateway got an answer (and when the ping could not be made at all: nothing is done on a guess).
bool ping_answers(const esp_ip4_addr_t& gateway) {
  PingRound round{xSemaphoreCreateBinary(), 0};
  if (round.done == nullptr) return true;
  esp_ping_config_t config = ESP_PING_DEFAULT_CONFIG();
  config.target_addr.type = IPADDR_TYPE_V4;
  config.target_addr.u_addr.ip4.addr = gateway.addr;
  config.count = 3;
  config.interval_ms = 400;
  config.timeout_ms = 1200;
  const esp_ping_callbacks_t callbacks = {.cb_args = &round, .on_ping_success = nullptr, .on_ping_timeout = nullptr, .on_ping_end = &on_ping_end};
  esp_ping_handle_t session = nullptr;
  bool answered = true;
  if (esp_ping_new_session(&config, &callbacks, &session) == ESP_OK) {
    esp_ping_start(session);
    if (xSemaphoreTake(round.done, pdMS_TO_TICKS(8000)) == pdTRUE) answered = gatewayrescue::ping_round_answered(round.replies);
    esp_ping_delete_session(session);
  }
  vSemaphoreDelete(round.done);
  return answered;
}

struct ArpAsk {
  esp_netif_t* netif;
  ip4_addr_t address;
  bool known;
};

// Runs in the task of the network stack: is the gateway in the address table, and ask for it again so that the table stays true.
esp_err_t arp_look(void* argument) {
  auto* ask = static_cast<ArpAsk*>(argument);
  auto* stack = static_cast<struct netif*>(esp_netif_get_netif_impl(ask->netif));
  if (stack == nullptr) return ESP_FAIL;
  struct eth_addr* hardware = nullptr;
  const ip4_addr_t* found = nullptr;
  ask->known = etharp_find_addr(stack, &ask->address, &hardware, &found) >= 0;
  etharp_request(stack, &ask->address);
  return ESP_OK;
}

// Does anything answer the screen on this interface? No address or no gateway: no.
bool interface_answers(const char* key, bool rescue_open) {
  esp_netif_t* netif = esp_netif_get_handle_from_ifkey(key);
  esp_netif_ip_info_t info{};
  if (netif == nullptr || esp_netif_get_ip_info(netif, &info) != ESP_OK || info.ip.addr == 0 || info.gw.addr == 0) return false;
  const bool ping = gatewayrescue::ping_tells(rescue_open, esp_netif_htonl(info.gw.addr)) && ping_answers(info.gw);
  ArpAsk ask{netif, {}, false};
  ask.address.addr = info.gw.addr;
  const bool arp = esp_netif_tcpip_exec(arp_look, &ask) == ESP_OK && ask.known;
  return gatewayrescue::answered(ping, arp);
}

bool round_answered_now(bool rescue_open) {
  bool answered = false;
  if (g_config.fixed_cable) answered = interface_answers("ETH_DEF", rescue_open) || answered;
  if (g_config.fixed_wifi) answered = interface_answers("WIFI_STA_DEF", rescue_open) || answered;
  return answered;
}

bool open_network(const std::string& name, const std::string& password) {
#if CONFIG_SOLAR_WIFI
  return solar_wifi_rescue_open(name.c_str(), password.c_str()) == ESP_OK;
#else
  (void)name;
  (void)password;
  return false;   // no radio in this image: the rule never starts here (applies), this only keeps the file compiling
#endif
}

void close_network() {
#if CONFIG_SOLAR_WIFI
  solar_wifi_rescue_close();
#endif
}

void rescue_task(void*) {
  gatewayrescue::Watch watch(g_config.after_s);
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(gatewayrescue::kProbeEveryMs));
    const bool answered = round_answered_now(watch.open());
    const bool keep_open = g_config.update_running != nullptr && g_config.update_running();
    switch (watch.look(now_ms(), answered, keep_open)) {
      case gatewayrescue::Action::kNone: break;
      case gatewayrescue::Action::kOpen: {
        std::uint8_t mac[6] = {0};
        esp_read_mac(mac, ESP_MAC_WIFI_STA);
        std::uint8_t random[gatewayrescue::kPasswordLength];
        esp_fill_random(random, sizeof random);
        const std::string name = gatewayrescue::rescue_ssid(mac + 3);
        const std::string password = gatewayrescue::rescue_password(random, sizeof random);
        if (!password.empty() && open_network(name, password)) {
          {
            std::lock_guard<std::mutex> guard(g_lock);
            g_status = name + " / " + password;
          }
          ESP_LOGW(kTag, "fixed address and no answer from the gateway for %d s: rescue network \"%s\" with password %s; nothing is erased", g_config.after_s, name.c_str(), password.c_str());
        } else {
          ESP_LOGE(kTag, "the rescue network could not be opened: trying again");
          watch.open_failed();
        }
        break;
      }
      case gatewayrescue::Action::kClose:
        close_network();
        {
          std::lock_guard<std::mutex> guard(g_lock);
          g_status.clear();
        }
        ESP_LOGW(kTag, "the gateway answers again: the rescue network is closed");
        break;
    }
  }
}

}  // namespace

void start(const Config& config) {
  if (!gatewayrescue::applies(config.enabled, config.radio_in_image, config.fixed_cable, config.fixed_wifi)) return;
  g_config = config;
  // The Wi-Fi driver may read the flash: the stack stays in the internal memory.
  if (xTaskCreate(rescue_task, "gw-rescue", 6144, nullptr, 2, nullptr) != pdPASS) ESP_LOGE(kTag, "the watch of the gateway could not be started");
}

std::string status() {
  std::lock_guard<std::mutex> guard(g_lock);
  return g_status;
}

}  // namespace armor::solarhmi::rescue
