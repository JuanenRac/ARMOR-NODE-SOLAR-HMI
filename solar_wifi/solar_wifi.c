// ARMOR-NODE-SOLAR-HMI - Wi-Fi through the ESP32-C6 (see include/solar_wifi.h).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include "solar_wifi.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_attr.h"
#include "esp_check.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"

static const char* TAG = "solar-wifi";
static char s_address[20];
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static bool s_radio_ready = false;   // the driver and its handlers exist
static bool s_started = false;       // esp_wifi_start was called
static volatile bool s_join = false; // a network was asked for: keep trying to join it
static volatile bool s_scanning = false;
static esp_netif_t* s_station = NULL;
static char s_fixed_address[20];   // "" with DHCP

// esp_hosted restarts the whole chip (with abort) when the SDIO link to the radio fails, which looks like any other crash. The linker sends its call through here
// (CMakeLists.txt), so that the next start can say it. The mark is kept over a restart, not over a power cut.
#define LINK_FAILED_MARK 0x51D10FA1u
RTC_NOINIT_ATTR static uint32_t s_link_failed;
int __real_eh_host_port_restart_host(void);
int __wrap_eh_host_port_restart_host(void) {
  s_link_failed = LINK_FAILED_MARK;
  ESP_EARLY_LOGE("solar-wifi", "the SDIO link to the ESP32-C6 failed: restarting");
  return __real_eh_host_port_restart_host();
}

int solar_wifi_link_failed_before(void) {
  const int failed = s_link_failed == LINK_FAILED_MARK;
  s_link_failed = 0;
  return failed;
}

static void set_address(const char* text) {
  portENTER_CRITICAL(&s_lock);
  strlcpy(s_address, text, sizeof s_address);
  portEXIT_CRITICAL(&s_lock);
}

static void on_event(void* arg, esp_event_base_t base, int32_t id, void* data) {
  (void)arg;
  if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
    if (s_join) esp_wifi_connect();
  } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_CONNECTED) {
    if (s_fixed_address[0] != '\0') set_address(s_fixed_address);   // a fixed address needs no lease to be there
  } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
    set_address("");
    if (s_join && !s_scanning) esp_wifi_connect();   // while the networks are searched the radio is left alone
  } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
    const ip_event_got_ip_t* event = (const ip_event_got_ip_t*)data;
    char text[20];
    snprintf(text, sizeof text, IPSTR, IP2STR(&event->ip_info.ip));
    set_address(text);
    ESP_LOGI(TAG, "address %s", text);
  }
}

// The driver, once: it is the same for joining a network and for searching them.
static esp_err_t radio_ready(void) {
  if (s_radio_ready) return ESP_OK;
  esp_err_t error = esp_netif_init();
  if (error != ESP_OK && error != ESP_ERR_INVALID_STATE) return error;
  error = esp_event_loop_create_default();
  if (error != ESP_OK && error != ESP_ERR_INVALID_STATE) return error;
  // below the priority of the cable network, so that the cable keeps the default route while it has an address
  esp_netif_inherent_config_t base = ESP_NETIF_INHERENT_DEFAULT_WIFI_STA();
  base.route_prio = 20;
  // A setup that failed further down is tried again by the next search or join: the interface exists then, and making a second one of the same name stops the chip.
  if (s_station == NULL) s_station = esp_netif_create_wifi(WIFI_IF_STA, &base);
  else ESP_LOGW(TAG, "the radio is set up again after a setup that did not finish");
  if (s_station == NULL) return ESP_ERR_NO_MEM;
  ESP_RETURN_ON_ERROR(esp_wifi_set_default_wifi_sta_handlers(), TAG, "the station handlers");

  const wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
  ESP_RETURN_ON_ERROR(esp_wifi_init(&init), TAG, "the ESP32-C6 does not answer");
  ESP_RETURN_ON_ERROR(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL), TAG, "the radio events");
  ESP_RETURN_ON_ERROR(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL), TAG, "the address events");
  ESP_RETURN_ON_ERROR(esp_wifi_set_storage(WIFI_STORAGE_RAM), TAG, "the storage");
  ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_STA), TAG, "station mode");
  s_radio_ready = true;
  return ESP_OK;
}

// Stops the DHCP client of the station and gives it the fixed address. The DNS server is the one given or, without one, the gateway.
static esp_err_t apply_fixed(const solar_wifi_fixed_t* fixed) {
  esp_netif_ip_info_t info = {0};
  if (fixed->ip == NULL || fixed->mask == NULL || esp_netif_str_to_ip4(fixed->ip, &info.ip) != ESP_OK || esp_netif_str_to_ip4(fixed->mask, &info.netmask) != ESP_OK) return ESP_ERR_INVALID_ARG;
  if (fixed->gateway != NULL && fixed->gateway[0] != '\0' && esp_netif_str_to_ip4(fixed->gateway, &info.gw) != ESP_OK) return ESP_ERR_INVALID_ARG;
  const esp_err_t stopped = esp_netif_dhcpc_stop(s_station);
  if (stopped != ESP_OK && stopped != ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED) return stopped;
  esp_err_t error = esp_netif_set_ip_info(s_station, &info);
  if (error != ESP_OK) {
    esp_netif_dhcpc_start(s_station);
    return error;
  }
  esp_netif_dns_info_t dns = {0};
  dns.ip.type = ESP_IPADDR_TYPE_V4;
  const char* server = fixed->dns != NULL && fixed->dns[0] != '\0' ? fixed->dns : fixed->gateway;
  if (server != NULL && server[0] != '\0' && esp_netif_str_to_ip4(server, &dns.ip.u_addr.ip4) == ESP_OK) esp_netif_set_dns_info(s_station, ESP_NETIF_DNS_MAIN, &dns);
  strlcpy(s_fixed_address, fixed->ip, sizeof s_fixed_address);
  return ESP_OK;
}

esp_err_t solar_wifi_start(const char* ssid, const char* password, const solar_wifi_fixed_t* fixed) {
  if (ssid == NULL || ssid[0] == '\0') return ESP_ERR_INVALID_ARG;
  ESP_RETURN_ON_ERROR(radio_ready(), TAG, "the radio");
  if (fixed != NULL) {
    const esp_err_t error = apply_fixed(fixed);
    if (error != ESP_OK) ESP_LOGW(TAG, "the fixed address was not applied (%s), DHCP is used", esp_err_to_name(error));
    else ESP_LOGI(TAG, "fixed address %s", s_fixed_address);
  }
  wifi_config_t station = {0};
  // the two fields need no final zero when they are full
  memcpy(station.sta.ssid, ssid, strnlen(ssid, sizeof station.sta.ssid));
  if (password != NULL) memcpy(station.sta.password, password, strnlen(password, sizeof station.sta.password));
  ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_STA, &station), TAG, "the network");
  s_join = true;
  if (s_started) return esp_wifi_connect();
  const esp_err_t error = esp_wifi_start();
  if (error == ESP_OK) s_started = true;
  return error;
}

void solar_wifi_address(char* out, size_t size) {
  portENTER_CRITICAL(&s_lock);
  strlcpy(out, s_address, size);
  portEXIT_CRITICAL(&s_lock);
}

static int stronger_first(const void* a, const void* b) {
  const solar_wifi_network_t* x = (const solar_wifi_network_t*)a;
  const solar_wifi_network_t* y = (const solar_wifi_network_t*)b;
  return (int)y->rssi - (int)x->rssi;
}

int solar_wifi_scan(solar_wifi_network_t* out, int max) {
  if (out == NULL || max <= 0) return -ESP_ERR_INVALID_ARG;
  esp_err_t error = radio_ready();
  if (error != ESP_OK) return -(int)error;
  if (!s_started) {
    error = esp_wifi_start();
    if (error != ESP_OK) return -(int)error;
    s_started = true;
  }
  s_scanning = true;
  esp_wifi_disconnect();   // a pending attempt to join would make the search fail; it is taken up again below
  wifi_scan_config_t config = {0};
  config.scan_type = WIFI_SCAN_TYPE_ACTIVE;
  config.scan_time.active.min = 100;
  config.scan_time.active.max = 300;
  error = esp_wifi_scan_start(&config, true);
  int result = 0;
  if (error != ESP_OK) {
    result = -(int)error;
  } else {
    uint16_t count = 0;
    esp_wifi_scan_get_ap_num(&count);
    if (count > 40) count = 40;
    wifi_ap_record_t* records = (wifi_ap_record_t*)calloc(count ? count : 1, sizeof(wifi_ap_record_t));
    if (records == NULL) {
      result = -ESP_ERR_NO_MEM;
    } else {
      esp_wifi_scan_get_ap_records(&count, records);
      for (uint16_t i = 0; i < count; ++i) {
        const char* name = (const char*)records[i].ssid;
        if (name[0] == '\0') continue;   // a hidden network has no name to show
        int at = -1;
        for (int j = 0; j < result; ++j)
          if (strncmp(out[j].ssid, name, sizeof out[j].ssid) == 0) at = j;
        if (at >= 0) {   // the same name on several access points: the strongest one counts
          if (records[i].rssi > out[at].rssi) {
            out[at].rssi = records[i].rssi;
            out[at].channel = records[i].primary;
          }
          continue;
        }
        if (result >= max) continue;
        strlcpy(out[result].ssid, name, sizeof out[result].ssid);
        out[result].rssi = records[i].rssi;
        out[result].channel = records[i].primary;
        out[result].secure = records[i].authmode != WIFI_AUTH_OPEN;
        ++result;
      }
      free(records);
      qsort(out, (size_t)result, sizeof out[0], stronger_first);
    }
  }
  s_scanning = false;
  if (s_join) esp_wifi_connect();
  return result;
}
