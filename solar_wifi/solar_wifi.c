// ARMOR-NODE-SOLAR-HMI - Wi-Fi through the ESP32-C6 (see include/solar_wifi.h).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include "solar_wifi.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static void set_address(const char* text) {
  portENTER_CRITICAL(&s_lock);
  strlcpy(s_address, text, sizeof s_address);
  portEXIT_CRITICAL(&s_lock);
}

static void on_event(void* arg, esp_event_base_t base, int32_t id, void* data) {
  (void)arg;
  if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
    if (s_join) esp_wifi_connect();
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
  if (esp_netif_create_wifi(WIFI_IF_STA, &base) == NULL) return ESP_ERR_NO_MEM;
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

esp_err_t solar_wifi_start(const char* ssid, const char* password) {
  if (ssid == NULL || ssid[0] == '\0') return ESP_ERR_INVALID_ARG;
  ESP_RETURN_ON_ERROR(radio_ready(), TAG, "the radio");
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
