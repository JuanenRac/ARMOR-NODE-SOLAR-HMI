// ARMOR-NODE-SOLAR-HMI radio firmware - the ESP32-C6 of the board starts its settings store and its event loop; the esp_hosted component starts the SDIO link to the screen and
// serves the radio to it (Wi-Fi as a station and as a rescue access point, the search of networks, its version and the update of this very image). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "esp_err.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"

static const char* TAG = "radio-c6";

void app_main(void) {
  esp_err_t error = nvs_flash_init();
  if (error == ESP_ERR_NVS_NO_FREE_PAGES || error == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    // the radio keeps nothing of its own there that the screen does not set again
    ESP_ERROR_CHECK(nvs_flash_erase());
    error = nvs_flash_init();
  }
  ESP_ERROR_CHECK(error);
  ESP_ERROR_CHECK(esp_event_loop_create_default());
  ESP_LOGI(TAG, "radio of ARMOR-NODE-SOLAR-HMI started");
}
