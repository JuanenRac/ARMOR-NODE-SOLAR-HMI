// ARMOR-NODE-SOLAR-HMI - the update of the radio chip from the screen (see radio_ota.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include "radio_ota.hpp"

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include "board_info.hpp"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ota.hpp"
#include "radio_image.hpp"
#include "sdkconfig.h"
#if CONFIG_SOLAR_WIFI
#include "solar_wifi.h"

// The image of the ESP32-C6, embedded by solar_wifi/CMakeLists.txt after it checked it against core/radio_image.hpp.
extern "C" const std::uint8_t _binary_radio_c6_image_bin_start[];
extern "C" const std::uint8_t _binary_radio_c6_image_bin_end[];
#endif

namespace armor::solarhmi::radio_ota {
namespace {

const char* TAG = "radio-update";

std::mutex g_lock;
radio::Progress g_progress;      // under g_lock
web::Radio g_seen;               // under g_lock: the last answer of the radio chip
std::atomic<bool> g_busy{false};

void set(const radio::Progress& progress) {
  const std::lock_guard<std::mutex> guard(g_lock);
  g_progress = progress;
}

class Notes : public radio::Watcher {
 public:
  void at(const radio::Progress& progress) override {
    // the writing is told every 64 KB in the log, every piece to the pages
    if (progress.step != last_ || progress.sent / 65536 != told_ / 65536) {
      ESP_LOGI(TAG, "%s %u / %u", radio::step_name(progress.step), static_cast<unsigned>(progress.sent), static_cast<unsigned>(progress.total));
      last_ = progress.step;
      told_ = progress.sent;
    }
    set(progress);
  }

 private:
  radio::Step last_ = radio::Step::kIdle;
  std::size_t told_ = 0;
};

#if CONFIG_SOLAR_WIFI
class BoardLink : public radio::Link {
 public:
  bool version(std::uint32_t out[3]) override { return solar_wifi_radio_version(out) == ESP_OK; }
  bool begin() override { return said("begin", solar_wifi_radio_ota_begin()); }
  bool write(const std::uint8_t* data, std::size_t size) override {
    // the library may take less in one call than the pieces of core/radio_update.hpp
    const std::size_t most = solar_wifi_radio_ota_chunk();
    for (std::size_t at = 0; at < size;) {
      const std::size_t now = size - at < most ? size - at : most;
      if (!said("write", solar_wifi_radio_ota_write(data + at, now))) return false;
      at += now;
    }
    return true;
  }
  bool end() override { return said("end", solar_wifi_radio_ota_end()); }
  bool activate() override { return said("activate", solar_wifi_radio_ota_activate()); }

 private:
  static bool said(const char* what, esp_err_t error) {
    if (error != ESP_OK) ESP_LOGW(TAG, "the ESP32-C6 refused %s: %s", what, esp_err_to_name(error));
    return error == ESP_OK;
  }
};

// The image carried inside the firmware. With CONFIG_SPIRAM_RODATA (sdkconfig.defaults) the read-only data was copied to PSRAM at the start, so the bytes are read in place: a
// write to the flash meanwhile (the settings, the log) cannot stall them, and esp_hosted copies every piece into its own buffer before the SDIO transfer. A build that keeps
// them in the flash copies them to PSRAM first. The size is checked here, the rest (SHA-256, chip, version) by radio::run before the link is used.
const std::uint8_t* read_image(std::size_t& size, bool& copied, std::string& error) {
  copied = false;
  size = static_cast<std::size_t>(_binary_radio_c6_image_bin_end - _binary_radio_c6_image_bin_start);
  if (size != radio::kImage.size) {
    error = "radio_bad_size";
    return nullptr;
  }
#if CONFIG_SPIRAM_RODATA
  return _binary_radio_c6_image_bin_start;
#else
  auto* data = static_cast<std::uint8_t*>(heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (data == nullptr) {
    error = "low_memory";
    return nullptr;
  }
  std::memcpy(data, _binary_radio_c6_image_bin_start, size);
  copied = true;
  return data;
#endif
}

void run_task(void*) {
  radio::Progress reading;
  reading.step = radio::Step::kReading;
  reading.total = radio::kImage.size;
  set(reading);
  std::size_t size = 0;
  bool copied = false;
  std::string error;
  const std::uint8_t* data = read_image(size, copied, error);
  radio::Progress last;
  if (data == nullptr) {
    last.step = radio::Step::kFailed;
    last.reason = error;
    set(last);
  } else {
    BoardLink link;
    Notes notes;
    last = radio::run(link, data, size, radio::kImage, &notes);
    if (copied) heap_caps_free(const_cast<std::uint8_t*>(data));
  }
  if (last.step == radio::Step::kDone) {
    // the C6 starts its new image after its own short wait; the screen restarts after it, and its start resets the C6 and joins it again
    ESP_LOGW(TAG, "the ESP32-C6 has firmware %s set to start: restarting the screen", radio::kImage.version);
    vTaskDelay(pdMS_TO_TICKS(2000));
    xTaskCreate(
        [](void*) {
          vTaskDelay(pdMS_TO_TICKS(15000));
          ESP_LOGE(TAG, "the restart did not return, stopping the chip");
          abort();
        },
        "radio-guard", 3072, nullptr, configMAX_PRIORITIES - 2, nullptr);
    esp_restart();
  }
  ESP_LOGW(TAG, "the update of the ESP32-C6 did not finish: %s; it keeps the firmware it had", last.reason.c_str());
  g_busy.store(false);
  vTaskDelete(nullptr);
}
#endif

}  // namespace

void fill(web::Radio& out) {
  out.image = radio::kImage.version;
  out.offer = radio::may_offer(out.state, out.coprocessor, radio::kImage);
  const radio::Progress now = progress();
  out.update = radio::step_name(now.step);
  out.reason = now.reason;
  out.sent = static_cast<long long>(now.sent);
  out.total = static_cast<long long>(now.total);
#if !CONFIG_SOLAR_WIFI
  out.image.clear();
  out.offer = false;
#endif
}

std::string start() {
#if CONFIG_SOLAR_WIFI
  if (radio::kImage.size == 0) return "radio_no_image";
  if (ota::progress().phase != update_progress::Phase::kIdle) return "busy";   // the screen's own update goes first
  bool idle = false;
  if (!g_busy.compare_exchange_strong(idle, true)) return "busy";
  ESP_LOGW(TAG, "update of the ESP32-C6 to %s asked, with the image inside the firmware", radio::kImage.version);
  set(radio::Progress{});
  // the stack holds the steps and the log; the image itself is in PSRAM
  if (xTaskCreate(run_task, "radio-update", 6144, nullptr, 4, nullptr) != pdPASS) {
    g_busy.store(false);
    return "low_memory";
  }
  return "";
#else
  return "not_available";
#endif
}

radio::Progress progress() {
  const std::lock_guard<std::mutex> guard(g_lock);
  return g_progress;
}

void watch() {
#if CONFIG_SOLAR_WIFI
  // the first look after the start has settled, then every minute (an answer once told is kept by solar_wifi_versions, so later looks cost nothing)
  const auto task = [](void*) {
    vTaskDelay(pdMS_TO_TICKS(30000));
    for (;;) {
      const web::Radio now = board_info::radio_now();
      {
        const std::lock_guard<std::mutex> guard(g_lock);
        g_seen = now;
      }
      vTaskDelay(pdMS_TO_TICKS(60000));
    }
  };
  if (xTaskCreate(task, "radio-watch", 4096, nullptr, 2, nullptr) != pdPASS) ESP_LOGW(TAG, "no task to watch the radio chip");
#endif
}

web::Radio seen() {
  web::Radio out;
  {
    const std::lock_guard<std::mutex> guard(g_lock);
    out = g_seen;
  }
  fill(out);
  return out;
}

}  // namespace armor::solarhmi::radio_ota
