// ARMOR-NODE-SOLAR-HMI - the update of the radio chip from the screen (see radio_ota.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "radio_ota.hpp"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <sys/stat.h>

#include "update_gate.hpp"
#include "board_info.hpp"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ota.hpp"
#include "sd_card.hpp"
#include "sdkconfig.h"
#if CONFIG_SOLAR_WIFI
#include "solar_wifi.h"
#endif

namespace armor::solarhmi::radio_ota {
namespace {

const char* TAG = "radio-update";

// What the last look at the card found.
enum class Found { kNotLooked, kOff, kNoCard, kNoFile, kBadCard, kCard };

std::mutex g_lock;
radio::Progress g_progress;      // under g_lock
web::Radio g_seen;               // under g_lock: the last answer of the radio chip
Found g_found = Found::kNotLooked;   // under g_lock
radio::Card g_card;              // under g_lock: valid when g_found is kCard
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

std::string path_of(const std::string& name) { return std::string(sd::kRoot) + radio::kCardFolder + "/" + name; }

// The words of the pages for what the card said, given the version the C6 runs ("" when not known). The code is the one of web::Radio::card.
struct Judged {
  std::string code;   // "", "off", "no_card", "no_file", "bad", "sign", "same", "unknown" or "ready"
  std::string version;   // of the card, when its signature is right
  bool ready = false;
};

Judged judged(const std::string& running) {
  Found found;
  radio::Card card;
  {
    const std::lock_guard<std::mutex> guard(g_lock);
    found = g_found;
    card = g_card;
  }
  Judged out;
  switch (found) {
    case Found::kNotLooked: return out;
    case Found::kOff: out.code = "off"; return out;
    case Found::kNoCard: out.code = "no_card"; return out;
    case Found::kNoFile: out.code = "no_file"; return out;
    case Found::kBadCard: out.code = "bad"; return out;
    case Found::kCard: break;
  }
  const radio::Verdict verdict = radio::judge(card, running);
  if (verdict == radio::Verdict::kReady) {
    out.code = "ready";
    out.ready = true;
  } else {
    out.code = radio::verdict_word(verdict);
  }
  if (verdict == radio::Verdict::kReady || verdict == radio::Verdict::kNotNewer || verdict == radio::Verdict::kUnknownRunning) out.version = card.version;
  return out;
}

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

// The whole image from the card into PSRAM, with the lock of the card held only while it is read: the transfer to the C6 never touches the card, so the two never share the controller at
// the same time. The size is the card's; the rest (SHA-256, chip, version) is proved by radio::run before the link is used.
std::uint8_t* read_image(const radio::Card& card, std::string& error) {
  const std::unique_lock<std::mutex> files = sd::lock();
  if (!sd::ready()) {
    error = "radio_no_image";
    return nullptr;
  }
  const std::string path = path_of(card.file);
  struct stat info {};
  if (stat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode) || static_cast<std::size_t>(info.st_size) != card.size) {
    error = "radio_bad_size";
    return nullptr;
  }
  auto* data = static_cast<std::uint8_t*>(heap_caps_malloc(card.size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (data == nullptr) {
    error = "low_memory";
    return nullptr;
  }
  std::FILE* file = std::fopen(path.c_str(), "rb");
  const bool good = file != nullptr && std::fread(data, 1, card.size, file) == card.size;
  if (file != nullptr) std::fclose(file);
  if (!good) {
    heap_caps_free(data);
    error = "radio_bad_size";
    return nullptr;
  }
  return data;
}

void run_task(void*) {
  radio::Card card;
  {
    const std::lock_guard<std::mutex> guard(g_lock);
    card = g_card;
  }
  radio::Progress reading;
  reading.step = radio::Step::kReading;
  reading.total = card.size;
  set(reading);
  std::string error;
  std::uint8_t* data = read_image(card, error);
  radio::Progress last;
  if (data == nullptr) {
    last.step = radio::Step::kFailed;
    last.reason = error;
    set(last);
  } else {
    BoardLink link;
    Notes notes;
    last = radio::run(link, data, card.size, radio::pinned_of(card), &notes);
    heap_caps_free(data);
  }
  if (last.step == radio::Step::kDone) {
    // the C6 starts its new image after its own short wait; the screen restarts after it, and its start resets the C6 and joins it again
    ESP_LOGW(TAG, "the ESP32-C6 has firmware %s set to start: restarting the screen", card.version.c_str());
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
  update_gate::screen().release();
  vTaskDelete(nullptr);
}
#endif

}  // namespace

void fill(web::Radio& out) {
  const Judged now_judged = judged(out.coprocessor);
  out.image = now_judged.version;
  out.card = now_judged.code;
  out.offer = radio::may_offer(out.state, now_judged.ready);
  const radio::Progress now = progress();
  out.update = radio::step_name(now.step);
  out.reason = now.reason;
  out.sent = static_cast<long long>(now.sent);
  out.total = static_cast<long long>(now.total);
#if !CONFIG_SOLAR_WIFI
  out.image.clear();
  out.card.clear();
  out.offer = false;
#endif
}

std::string look() {
#if CONFIG_SOLAR_WIFI
  if (g_busy.load()) return "busy";
  Found found = Found::kNoFile;
  radio::Card card;
  const sd::Status status = sd::status();
  if (status.state == sd::State::kOff) {
    found = Found::kOff;
  } else {
    if (status.state == sd::State::kNoCard) sd::ask();
    const std::unique_lock<std::mutex> files = sd::lock();
    if (!sd::ready()) {
      found = Found::kNoCard;
    } else {
      const std::string path = path_of(radio::kCardFile);
      struct stat info {};
      if (stat(path.c_str(), &info) == 0 && S_ISREG(info.st_mode)) {
        std::string text;
        if (info.st_size > 0 && static_cast<std::size_t>(info.st_size) <= radio::kMaxCardText) {
          text.resize(static_cast<std::size_t>(info.st_size));
          std::FILE* file = std::fopen(path.c_str(), "rb");
          const bool good = file != nullptr && std::fread(text.data(), 1, text.size(), file) == text.size();
          if (file != nullptr) std::fclose(file);
          if (!good) text.clear();
        }
        found = radio::parse_card(text, card) ? Found::kCard : Found::kBadCard;
      }
    }
  }
  const std::lock_guard<std::mutex> guard(g_lock);
  g_found = found;
  g_card = found == Found::kCard ? card : radio::Card{};
  return "";
#else
  return "not_available";
#endif
}

void look_later() {
#if CONFIG_SOLAR_WIFI
  static std::atomic<bool> looking{false};
  bool idle = false;
  if (!looking.compare_exchange_strong(idle, true)) return;
  const auto task = [](void* flag) {
    look();
    static_cast<std::atomic<bool>*>(flag)->store(false);
    vTaskDelete(nullptr);
  };
  if (xTaskCreate(task, "radio-look", 4096, &looking, 3, nullptr) != pdPASS) looking.store(false);
#endif
}

std::string start() {
#if CONFIG_SOLAR_WIFI
  if (ota::progress().phase != update_progress::Phase::kIdle) return "busy";   // the screen's own update goes first
  // the card is looked at again now, and the verdict is taken against what the C6 runs at this moment: what was offered a minute ago does not count
  look();
  const web::Radio running = board_info::radio_now();
  if (!judged(running.coprocessor).ready || running.state == "none") return "radio_no_image";
  bool idle = false;
  if (!g_busy.compare_exchange_strong(idle, true)) return "busy";
  if (!update_gate::screen().take()) {   // the screen is installing: one update at a time, the end of either restarts the board
    g_busy.store(false);
    return "busy";
  }
  ESP_LOGW(TAG, "update of the ESP32-C6 asked, with the image of the microSD card");
  set(radio::Progress{});
  // the stack holds the steps and the log; the image itself is in PSRAM
  if (xTaskCreate(run_task, "radio-update", 6144, nullptr, 4, nullptr) != pdPASS) {
    g_busy.store(false);
    update_gate::screen().release();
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
  // the first look after the start has settled, then every minute (an answer once told is kept by solar_wifi_versions, so later looks cost nothing). The card is looked at once each time
  // it is found in its slot: a small file, never the whole image, and never while the card is off.
  const auto task = [](void*) {
    vTaskDelay(pdMS_TO_TICKS(30000));
    bool looked_this_card = false;
    for (;;) {
      const web::Radio now = board_info::radio_now();
      {
        const std::lock_guard<std::mutex> guard(g_lock);
        g_seen = now;
      }
      if (sd::status().state != sd::State::kReady) {
        looked_this_card = false;
      } else if (!looked_this_card && !g_busy.load()) {
        look();
        looked_this_card = true;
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
