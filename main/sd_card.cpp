// ARMOR-NODE-SOLAR-HMI - the microSD card (see sd_card.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include "sd_card.hpp"

#include "driver/sdmmc_host.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sd_pwr_ctrl_by_on_chip_ldo.h"
#include "sdmmc_cmd.h"

namespace armor::solarhmi::sd {
namespace {

constexpr const char* TAG = "sdcard";
constexpr int kLdoChannel = 4;
constexpr int kLookMs = 3000;     // a mounted card is asked this often
constexpr int kRetryMs = 10000;   // an empty slot is tried this often

std::mutex g_files;                   // held by whoever uses the files, and to mount or unmount
std::mutex g_status_lock;
Status g_status;                      // under g_status_lock
sdmmc_card_t* g_card = nullptr;       // under g_files
sd_pwr_ctrl_handle_t g_power = nullptr;
bool (*g_wanted)() = nullptr;

void publish(const Status& now) {
  std::lock_guard<std::mutex> guard(g_status_lock);
  g_status = now;
}

// The radio may have started the controller already: that is not a failure of the card.
esp_err_t host_init() {
  const esp_err_t result = sdmmc_host_init();
  return result == ESP_ERR_INVALID_STATE ? ESP_OK : result;
}

bool mount() {
  if (g_power == nullptr) {
    sd_pwr_ctrl_ldo_config_t ldo{};
    ldo.ldo_chan_id = kLdoChannel;
    if (sd_pwr_ctrl_new_on_chip_ldo(&ldo, &g_power) != ESP_OK) {
      g_power = nullptr;
      return false;
    }
  }
  sdmmc_host_t host = SDMMC_HOST_DEFAULT();   // its deinit releases only the slot given (SDMMC_HOST_FLAG_DEINIT_ARG)
  host.slot = SDMMC_HOST_SLOT_0;
  host.max_freq_khz = SDMMC_FREQ_DEFAULT;
  host.init = host_init;
  host.pwr_ctrl_handle = g_power;
  sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();   // slot 0 uses its fixed pins
  slot.width = 4;
  slot.cd = SDMMC_SLOT_NO_CD;
  slot.wp = SDMMC_SLOT_NO_WP;
  esp_vfs_fat_sdmmc_mount_config_t config{};
  config.format_if_mount_failed = false;   // a card is never formatted by itself
  config.max_files = 4;
  config.allocation_unit_size = 16 * 1024;
  return esp_vfs_fat_sdmmc_mount(kRoot, &host, &slot, &config, &g_card) == ESP_OK;
}

void unmount() {
  if (g_card == nullptr) return;
  esp_vfs_fat_sdcard_unmount(kRoot, g_card);
  g_card = nullptr;
}

// One turn with g_files held; how long to wait before the next one.
int look() {
  if (g_wanted == nullptr || !g_wanted()) {
    unmount();
    publish({State::kOff, 0, 0});
    return kLookMs;
  }
  if (g_card != nullptr) {
    if (sdmmc_get_status(g_card) != ESP_OK) {
      ESP_LOGW(TAG, "the card stopped answering: released");
      unmount();
      publish({State::kNoCard, 0, 0});
    }
    return kLookMs;
  }
  if (mount()) {
    ESP_LOGI(TAG, "card mounted");
    publish({State::kReady, 0, 0});
    refresh_space();
    return kLookMs;
  }
  publish({State::kNoCard, 0, 0});
  return kRetryMs;
}

void task(void*) {
  vTaskDelay(pdMS_TO_TICKS(5000));   // after the radio has taken its slot
  while (true) {
    int wait = kLookMs;
    {
      std::unique_lock<std::mutex> files(g_files, std::try_to_lock);
      if (files.owns_lock()) wait = look();   // while a file is being moved the card is left alone
    }
    vTaskDelay(pdMS_TO_TICKS(wait));
  }
}

}  // namespace

void start(bool (*wanted)()) {
  g_wanted = wanted;
  if (xTaskCreate(task, "sdcard", 4096, nullptr, 2, nullptr) != pdPASS) ESP_LOGE(TAG, "the task of the card could not be made");
}

Status status() {
  std::lock_guard<std::mutex> guard(g_status_lock);
  return g_status;
}

std::unique_lock<std::mutex> lock() { return std::unique_lock<std::mutex>(g_files); }

bool ready() { return g_card != nullptr; }

void refresh_space() {
  std::uint64_t total = 0, free = 0;
  if (g_card == nullptr || esp_vfs_fat_info(kRoot, &total, &free) != ESP_OK) return;
  publish({State::kReady, total, free});
}

}  // namespace armor::solarhmi::sd
