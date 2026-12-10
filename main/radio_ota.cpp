// ARMOR-NODE-SOLAR-HMI - the update of the radio chip from the screen (see radio_ota.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include "radio_ota.hpp"

#include <sys/stat.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>

#include "board_info.hpp"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ota.hpp"
#include "radio_image.hpp"
#include "sd_card.hpp"
#include "sdkconfig.h"
#if CONFIG_SOLAR_WIFI
#include "solar_wifi.h"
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

std::string g_path;   // the image on the card, set by start() before the task

// The image, read whole: the card shares its controller with the link, so it is not read while the image is sent.
std::uint8_t* read_image(std::size_t& size, std::string& error) {
  size = 0;
  const std::unique_lock<std::mutex> files = sd::lock();
  if (!sd::ready()) {
    error = "no_card";
    return nullptr;
  }
  struct stat info {};
  if (stat(g_path.c_str(), &info) != 0) {
    error = "radio_no_file";
    return nullptr;
  }
  if (static_cast<std::size_t>(info.st_size) != radio::kImage.size) {
    error = "radio_bad_size";
    return nullptr;
  }
  auto* data = static_cast<std::uint8_t*>(heap_caps_malloc(radio::kImage.size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (data == nullptr) {
    error = "low_memory";
    return nullptr;
  }
  std::FILE* file = std::fopen(g_path.c_str(), "rb");
  const bool read = file != nullptr && std::fread(data, 1, radio::kImage.size, file) == radio::kImage.size;
  if (file != nullptr) std::fclose(file);
  if (!read) {
    heap_caps_free(data);
    error = "radio_no_file";
    return nullptr;
  }
  size = radio::kImage.size;
  return data;
}

void run_task(void*) {
  radio::Progress reading;
  reading.step = radio::Step::kReading;
  reading.total = radio::kImage.size;
  set(reading);
  std::size_t size = 0;
  std::string error;
  std::uint8_t* data = read_image(size, error);
  radio::Progress last;
  if (data == nullptr) {
    last.step = radio::Step::kFailed;
    last.reason = error;
    set(last);
  } else {
    BoardLink link;
    Notes notes;
    last = radio::run(link, data, size, radio::kImage, &notes);
    heap_caps_free(data);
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
  g_path = std::string(sd::kRoot) + "/" + radio::kImage.file;
  ESP_LOGW(TAG, "update of the ESP32-C6 to %s asked, from %s", radio::kImage.version, g_path.c_str());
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
