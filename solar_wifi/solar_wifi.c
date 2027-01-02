// ARMOR-NODE-SOLAR-HMI - Wi-Fi through the ESP32-C6 (see include/solar_wifi.h).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "solar_wifi.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_attr.h"
#include "esp_check.h"
#include "esp_event.h"
#include "esp_hosted.h"
#include "esp_hosted_host_fw_ver.h"
#include "esp_hosted_ota.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_timer.h"
#include "esp_wifi_default.h"
#include "freertos/FreeRTOS.h"
#include "solar_wifi_backoff.h"

static const char* TAG = "solar-wifi";
static volatile int s_power_save = 0;   // the radio sleeps between beacons: off by default, it is a screen on the wall
static volatile int s_ht20 = 1;         // a 20 MHz channel on 2.4 GHz
static volatile uint32_t s_reconnects = 0;     // cuts of the network since the start (not the ones asked for by a search or a change of network)
static volatile int s_last_reason = 0;         // the reason code of the last cut
static volatile uint32_t s_failures = 0;       // cuts in a row since the radio last held an address
static esp_timer_handle_t s_retry_timer = NULL;
static char s_address[20];
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static bool s_radio_ready = false;   // the driver and its handlers exist
static bool s_started = false;       // esp_wifi_start was called
static volatile bool s_join = false; // a network was asked for: keep trying to join it
static volatile bool s_asked_leave;   // the disconnection that solar_wifi_change asked for has not been told yet
static volatile bool s_scanning = false;
static esp_netif_t* s_station = NULL;
static esp_netif_t* s_access_point = NULL;   // made at the first rescue network, kept afterwards
static bool s_rescue_open = false;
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

// The way the radio is driven, which the C6 forgets when it starts again: power save off (or on, as asked) and the 20 MHz channel.
static void apply_options(void) {
  const esp_err_t saving = esp_wifi_set_ps(s_power_save ? WIFI_PS_MIN_MODEM : WIFI_PS_NONE);
  if (saving != ESP_OK) ESP_LOGW(TAG, "the power save of the radio could not be set (%s)", esp_err_to_name(saving));
  if (s_ht20) {
    const esp_err_t width = esp_wifi_set_bandwidth(WIFI_IF_STA, WIFI_BW_HT20);
    if (width != ESP_OK) ESP_LOGW(TAG, "the 20 MHz channel could not be set (%s)", esp_err_to_name(width));
  }
}

// The next try to join, after the wait of solar_wifi_backoff.h (the timer task runs it, so that the event task never waits).
static void retry_join(void* arg) {
  (void)arg;
  if (s_join && !s_scanning) esp_wifi_connect();
}

static void on_event(void* arg, esp_event_base_t base, int32_t id, void* data) {
  (void)arg;
  if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
    apply_options();
    if (s_join) esp_wifi_connect();
  } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_CONNECTED) {
    apply_options();
    if (s_fixed_address[0] != '\0') {   // a fixed address needs no lease to be there
      set_address(s_fixed_address);
      s_failures = 0;
    }
    ESP_LOGI(TAG, "joined (power save %s, %s)", s_power_save ? "on" : "off", s_ht20 ? "20 MHz channel" : "channel width left to the driver");
  } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
    set_address("");
    const wifi_event_sta_disconnected_t* event = (const wifi_event_sta_disconnected_t*)data;
    const bool ours = s_asked_leave && event != NULL && event->reason == WIFI_REASON_ASSOC_LEAVE;
    if (ours) s_asked_leave = false;
    if (ours) {
      ESP_LOGI(TAG, "left the network that was changed");
    } else if (s_join && !s_scanning) {   // while the networks are searched the radio is left alone
      s_reconnects = s_reconnects + 1;
      if (event != NULL) s_last_reason = event->reason;
      s_failures = s_failures + 1;
      const uint32_t wait = solar_wifi_retry_delay_ms(s_failures);
      ESP_LOGW(TAG, "network cut (reason %d, cut %u since the start): joining again in %u ms", event != NULL ? (int)event->reason : 0, (unsigned)s_reconnects, (unsigned)wait);
      bool waiting = false;
      if (s_retry_timer != NULL) {
        esp_timer_stop(s_retry_timer);   // an earlier wait still running is replaced (the error of a timer that was not running is of no interest)
        waiting = esp_timer_start_once(s_retry_timer, (uint64_t)wait * 1000u) == ESP_OK;
      }
      if (!waiting) esp_wifi_connect();   // no timer: as it was, at once
    } else {
      ESP_LOGW(TAG, "radio event: disconnected (reason %d) %s, not counted as a cut (up %lld s)", event != NULL ? (int)event->reason : 0, s_scanning ? "during a search" : "while no network is asked for", (long long)(esp_timer_get_time() / 1000000));
    }
  } else if (base == WIFI_EVENT && id != WIFI_EVENT_STA_START && id != WIFI_EVENT_STA_CONNECTED && id != WIFI_EVENT_STA_DISCONNECTED) {
    // every other event of the radio stack that the esp_hosted library of the C6 passes on (the low signal, the lost beacons, the end of a search...): its number and when it came, to tell a
    // short loss of the signal from a cut in the log of a board
    ESP_LOGI(TAG, "radio event %d (up %lld s)", (int)id, (long long)(esp_timer_get_time() / 1000000));
  } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
    const ip_event_got_ip_t* event = (const ip_event_got_ip_t*)data;
    char text[20];
    snprintf(text, sizeof text, IPSTR, IP2STR(&event->ip_info.ip));
    set_address(text);
    s_failures = 0;
    ESP_LOGI(TAG, "address %s", text);
  }
}

void solar_wifi_options(int power_save, int ht20) {
  s_power_save = power_save ? 1 : 0;
  s_ht20 = ht20 ? 1 : 0;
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
  if (s_retry_timer == NULL) {
    const esp_timer_create_args_t timer = {.callback = retry_join, .arg = NULL, .dispatch_method = ESP_TIMER_TASK, .name = "wifi-retry"};
    if (esp_timer_create(&timer, &s_retry_timer) != ESP_OK) {
      s_retry_timer = NULL;
      ESP_LOGW(TAG, "no timer for the wait before joining again: the radio joins again at once");
    }
  }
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
  // with several access points of the same name (a repeater, a mesh) the strongest one is joined, not the first one found
  station.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
  station.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
  ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_STA, &station), TAG, "the network");
  s_join = true;
  if (s_started) return esp_wifi_connect();
  const esp_err_t error = esp_wifi_start();
  if (error == ESP_OK) s_started = true;
  return error;
}

esp_err_t solar_wifi_change(const char* ssid, const char* password, const solar_wifi_fixed_t* fixed) {
  if (ssid == NULL || ssid[0] == '\0') return ESP_ERR_INVALID_ARG;
  if (!s_started) return ESP_ERR_INVALID_STATE;
  s_join = false;   // the disconnection below must not take up the old network again
  s_asked_leave = true;   // its notice may arrive after the new join was asked: it is not a cut of that network
  esp_wifi_disconnect();
  set_address("");
  if (fixed == NULL && s_fixed_address[0] != '\0') {
    s_fixed_address[0] = '\0';
    const esp_err_t dhcp = esp_netif_dhcpc_start(s_station);
    if (dhcp != ESP_OK && dhcp != ESP_ERR_ESP_NETIF_DHCP_ALREADY_STARTED) ESP_LOGW(TAG, "DHCP could not be started (%s)", esp_err_to_name(dhcp));
  }
  return solar_wifi_start(ssid, password, fixed);
}

int solar_wifi_visible(const char* ssid) {
  if (ssid == NULL || ssid[0] == '\0') return -ESP_ERR_INVALID_ARG;
  if (!s_started || s_scanning) return -ESP_ERR_INVALID_STATE;
  uint8_t name[33] = {0};
  strlcpy((char*)name, ssid, sizeof name);
  wifi_scan_config_t config = {0};
  config.ssid = name;
  config.show_hidden = true;
  config.scan_type = WIFI_SCAN_TYPE_ACTIVE;
  config.scan_time.active.min = 100;
  config.scan_time.active.max = 300;
  const esp_err_t error = esp_wifi_scan_start(&config, true);
  if (error != ESP_OK) return -(int)error;
  uint16_t count = 0;
  esp_wifi_scan_get_ap_num(&count);
  wifi_ap_record_t record;
  uint16_t one = 1;
  esp_wifi_scan_get_ap_records(&one, &record);   // frees the list the driver keeps
  return count > 0 ? 1 : 0;
}

esp_err_t solar_wifi_rescue_open(const char* ssid, const char* password) {
  if (ssid == NULL || ssid[0] == '\0' || password == NULL || strlen(password) < 8) return ESP_ERR_INVALID_ARG;   // never an open network
  ESP_RETURN_ON_ERROR(radio_ready(), TAG, "the radio");
  if (s_access_point == NULL) s_access_point = esp_netif_create_default_wifi_ap();
  if (s_access_point == NULL) return ESP_ERR_NO_MEM;
  wifi_config_t access_point = {0};
  strlcpy((char*)access_point.ap.ssid, ssid, sizeof access_point.ap.ssid);
  access_point.ap.ssid_len = (uint8_t)strlen((const char*)access_point.ap.ssid);
  strlcpy((char*)access_point.ap.password, password, sizeof access_point.ap.password);
  access_point.ap.channel = 1;
  access_point.ap.authmode = WIFI_AUTH_WPA2_PSK;
  access_point.ap.max_connection = 2;
  access_point.ap.beacon_interval = 100;
  ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_APSTA), TAG, "access point mode");
  ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_AP, &access_point), TAG, "the rescue network");
  if (!s_started) {
    const esp_err_t error = esp_wifi_start();
    if (error != ESP_OK) return error;
    s_started = true;
  }
  s_rescue_open = true;
  ESP_LOGW(TAG, "rescue network \"%s\" is open", ssid);
  return ESP_OK;
}

void solar_wifi_rescue_close(void) {
  if (!s_rescue_open) return;
  s_rescue_open = false;
  if (esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK) ESP_LOGW(TAG, "the rescue network could not be closed");
  else ESP_LOGW(TAG, "the rescue network is closed");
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

esp_err_t solar_wifi_signal(int* rssi, int* channel) {
  if (rssi == NULL || channel == NULL) return ESP_ERR_INVALID_ARG;
  if (!s_started) return ESP_ERR_INVALID_STATE;
  wifi_ap_record_t record = {0};
  const esp_err_t error = esp_wifi_sta_get_ap_info(&record);
  if (error != ESP_OK) return error;
  *rssi = record.rssi;
  *channel = record.primary;
  return ESP_OK;
}

esp_err_t solar_wifi_status(solar_wifi_status_t* out) {
  if (out == NULL) return ESP_ERR_INVALID_ARG;
  memset(out, 0, sizeof *out);
  out->reconnects = s_reconnects;
  out->last_reason = s_last_reason;
  if (!s_started) return ESP_ERR_INVALID_STATE;
  wifi_ap_record_t record = {0};
  const esp_err_t error = esp_wifi_sta_get_ap_info(&record);
  // The answer of the radio chip across the SDIO link can fail for a moment while the network is still joined: the reason is written once for each change, so that the log of a board
  // tells a failed question (here) from a real cut ("network cut" above). The coverage icon holds the last good signal meanwhile (core/wifi_smooth.hpp).
  static esp_err_t s_last_info_error = ESP_OK;
  if (error != s_last_info_error) {
    s_last_info_error = error;
    if (error != ESP_OK) ESP_LOGW(TAG, "the radio could not tell the network and the signal: %s (up %lld s)", esp_err_to_name(error), (long long)(esp_timer_get_time() / 1000000));
    else ESP_LOGI(TAG, "the radio tells the network and the signal again");
  }
  if (error != ESP_OK) return ESP_ERR_INVALID_STATE;
  if (record.rssi >= 0) ESP_LOGW(TAG, "the radio gave a signal of %d dBm for a joined network: not a reading", (int)record.rssi);
  out->rssi = record.rssi;
  out->channel = record.primary;
  strlcpy(out->ssid, (const char*)record.ssid, sizeof out->ssid);
  return ESP_OK;
}

esp_err_t solar_wifi_versions(solar_wifi_versions_t* out) {
  if (out == NULL) return ESP_ERR_INVALID_ARG;
  memset(out, 0, sizeof *out);
  out->host[0] = ESP_HOSTED_VERSION_MAJOR_1;
  out->host[1] = ESP_HOSTED_VERSION_MINOR_1;
  out->host[2] = ESP_HOSTED_VERSION_PATCH_1;
  if (!s_radio_ready) return ESP_ERR_INVALID_STATE;   // asking a radio that was never started would start nothing but a wait
  static esp_hosted_coprocessor_fwver_t version;   // it does not change while the screen runs: asked until it is told once
  static bool told = false;
  if (!told) {
    if (esp_hosted_get_coprocessor_fwversion(&version) != ESP_OK) return ESP_FAIL;
    told = true;
  }
  out->coprocessor[0] = version.major1;
  out->coprocessor[1] = version.minor1;
  out->coprocessor[2] = version.patch1;
  return ESP_OK;
}

// The link may be up before the Wi-Fi was ever asked for (esp_hosted starts it at the start of the screen): it is joined, or brought up, here.
static esp_err_t link_up(void) { return esp_hosted_connect_to_slave() == 0 ? ESP_OK : ESP_FAIL; }

esp_err_t solar_wifi_radio_version(uint32_t out[3]) {
  if (out == NULL) return ESP_ERR_INVALID_ARG;
  ESP_RETURN_ON_ERROR(link_up(), TAG, "the link to the ESP32-C6");
  esp_hosted_coprocessor_fwver_t version = {0};
  if (esp_hosted_get_coprocessor_fwversion(&version) != ESP_OK) return ESP_FAIL;
  out[0] = version.major1;
  out[1] = version.minor1;
  out[2] = version.patch1;
  return ESP_OK;
}

esp_err_t solar_wifi_radio_ota_begin(void) {
  ESP_RETURN_ON_ERROR(link_up(), TAG, "the link to the ESP32-C6");
  return esp_hosted_cp_ota_begin();
}

esp_err_t solar_wifi_radio_ota_write(const uint8_t* data, size_t size) {
  if (data == NULL || size == 0 || size > solar_wifi_radio_ota_chunk()) return ESP_ERR_INVALID_ARG;
  return esp_hosted_cp_ota_write(data, (uint32_t)size);
}

esp_err_t solar_wifi_radio_ota_end(void) { return esp_hosted_cp_ota_end(); }

esp_err_t solar_wifi_radio_ota_activate(void) { return esp_hosted_cp_ota_activate(); }

size_t solar_wifi_radio_ota_chunk(void) {
#ifdef EH_HOST_CP_OTA_CHUNK_MAX
  return EH_HOST_CP_OTA_CHUNK_MAX < 1024 ? (size_t)EH_HOST_CP_OTA_CHUNK_MAX : 1024;
#else
  return 1024;
#endif
}
