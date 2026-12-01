// ARMOR-NODE-SOLAR-HMI - Wi-Fi as a station through the ESP32-C6. The cable network keeps the default route while it has one.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// A fixed address, as texts "192.168.0.50". `gateway` and `dns` may be "" (the DNS is then the gateway).
typedef struct {
  const char* ip;
  const char* mask;
  const char* gateway;
  const char* dns;
} solar_wifi_fixed_t;

// Starts the radio and joins the network, with DHCP when `fixed` is NULL and with that address otherwise; it keeps trying after a cut.
// An error leaves the rest of the screen working.
esp_err_t solar_wifi_start(const char* ssid, const char* password, const solar_wifi_fixed_t* fixed);
// 1, once, when the run before restarted itself because the link to the ESP32-C6 failed (esp_hosted does that on its own).
int solar_wifi_link_failed_before(void);
// The address, or "" while there is none.
void solar_wifi_address(char* out, size_t size);

// One network found around the screen.
typedef struct {
  char ssid[33];
  int8_t rssi;       // dBm: the nearer to 0, the stronger
  uint8_t channel;
  uint8_t secure;    // 0: open, 1: it asks for a password
} solar_wifi_network_t;

// Searches the networks around (the radio is started if it was not running, without joining any) and blocks for a few seconds.
// Puts up to `max` networks in `out`, one per name, the strongest first. Returns how many, or a negative esp_err_t.
int solar_wifi_scan(solar_wifi_network_t* out, int max);

#ifdef __cplusplus
}
#endif
