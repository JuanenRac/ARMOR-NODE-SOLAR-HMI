// ARMOR-NODE-SOLAR-HMI - the board: screen, backlight, touch, bus and cable network. Every step answers with an error instead of stopping the program, so that a wrong guess about the
// board still leaves a log and whatever else works.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <stdbool.h>
#include <stddef.h>

#include "driver/i2c_master.h"
#include "esp_err.h"
#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

// The MIPI-DSI bus and the JD9165 panel. Draws the colour bars of the interface when the build asks for them.
esp_err_t board_display_start(void);
// 0..100.
void board_backlight(int percent);
// LVGL on the panel that board_display_start made.
esp_err_t board_lvgl_start(lv_display_t** display);
// The I2C bus. Writes the addresses that answered, as "0x14 0x18", or "none".
esp_err_t board_i2c_start(char* found, size_t size);
// That bus, for the other devices on it (the camera sensor): NULL before board_i2c_start made it.
i2c_master_bus_handle_t board_i2c_bus(void);
// The GT911 on that bus, joined to the screen. `address` gets the one it answered at.
esp_err_t board_touch_start(lv_display_t* display, int* address);
// A fixed address for an interface, as texts "192.168.0.50". `gateway` and `dns` may be "" (the DNS is then the gateway).
typedef struct {
  const char* ip;
  const char* mask;
  const char* gateway;
  const char* dns;
} board_static_ip_t;
// The cable network: with DHCP when `fixed` is NULL, with that address otherwise.
esp_err_t board_ethernet_start(const board_static_ip_t* fixed);
// "no cable", "cable, no address" or the address.
void board_ethernet_text(char* out, size_t size);
// The address, or "" while there is none.
void board_ethernet_address(char* out, size_t size);

#ifdef __cplusplus
}
#endif
