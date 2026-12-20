// ARMOR-NODE-SOLAR-HMI - Wi-Fi as a station through the ESP32-C6. The cable network keeps the default route while it has one.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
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
// Leaves the network it is joined or trying to join and takes this one instead (the backup network and the way back to the main one, core/wifi_fallback.hpp). With `fixed` NULL the
// address comes from DHCP. The radio must have been started by solar_wifi_start.
esp_err_t solar_wifi_change(const char* ssid, const char* password, const solar_wifi_fixed_t* fixed);
// 1 when a network with this name is on the air, searched without leaving the one that is joined; 0 when it is not; a negative esp_err_t when the search could not be made.
int solar_wifi_visible(const char* ssid);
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

// A temporary access point beside the station, for a screen whose fixed address leaves it with no gateway (core/gateway_rescue.hpp). The password has at least 8 symbols: an open network is
// never made. The radio is started if it was not running (a screen on the cable only). Not tried on a board.
esp_err_t solar_wifi_rescue_open(const char* ssid, const char* password);
// Takes the access point away again; the station and its address stay as they were.
void solar_wifi_rescue_close(void);

// The signal (dBm) and channel of the network that is joined. An error while none is.
esp_err_t solar_wifi_signal(int* rssi, int* channel);

// How the radio is driven; to be called before solar_wifi_start (it is applied when the radio starts and again at every join). `power_save` 1: the radio sleeps between beacons (the
// driver's default, which delays and drops packets); 0 (the default of this screen): it never sleeps. `ht20` 1 (default): a 20 MHz channel on 2.4 GHz; 0: the driver chooses.
void solar_wifi_options(int power_save, int ht20);

// What the radio can say of the link: the network and the signal while joined, and always how many times the network was cut since the start and why the last time (the code of the
// radio). Takes the radio's answer, so it is called from a task of its own, never from the drawing task. ESP_OK while joined, ESP_ERR_INVALID_STATE otherwise (the counters are filled
// in both cases).
typedef struct {
  int rssi;               // dBm, 0 when not joined
  int channel;            // 0 when not joined
  char ssid[33];          // "" when not joined
  uint32_t reconnects;    // cuts of the network since the start
  int last_reason;        // the reason code of the last cut, 0 for none yet
} solar_wifi_status_t;
esp_err_t solar_wifi_status(solar_wifi_status_t* out);

typedef struct {
  uint32_t host[3];          // the esp_hosted library of this image: major, minor, patch (always filled in)
  uint32_t coprocessor[3];   // the firmware of the ESP32-C6
} solar_wifi_versions_t;
// ESP_ERR_INVALID_STATE while the radio was never started; another error when the ESP32-C6 does not say.
esp_err_t solar_wifi_versions(solar_wifi_versions_t* out);

// The update of the firmware of the ESP32-C6 over the link (main/radio_update.cpp, core/radio_update.hpp). Each call blocks until the C6 answers or the link gives up; the link is
// brought up first when the radio was never started. What the C6 says it runs:
esp_err_t solar_wifi_radio_version(uint32_t out[3]);
esp_err_t solar_wifi_radio_ota_begin(void);
// At most solar_wifi_radio_ota_chunk() bytes at a time.
esp_err_t solar_wifi_radio_ota_write(const uint8_t* data, size_t size);
esp_err_t solar_wifi_radio_ota_end(void);
// Sets the new image to start (a C6 with firmware 2.6.0 or later; an older one did it at the end). The screen restarts afterwards, which resets the C6.
esp_err_t solar_wifi_radio_ota_activate(void);
size_t solar_wifi_radio_ota_chunk(void);

// The SDMMC controller carries the SDIO link to the ESP32-C6 (slot 1) and the microSD card (slot 0). Whoever mounts, checks or lets go of the card holds this lock, and every transfer
// of the link and every sector of the card takes it too (sdmmc_share.c, through the linker), so that a command of the card never runs in the middle of one of the link. Recursive.
void solar_wifi_bus_lock(void);
void solar_wifi_bus_unlock(void);

#ifdef __cplusplus
}
#endif
