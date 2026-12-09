// ARMOR-NODE-SOLAR-HMI - the settings and the log exported to the microSD card, and an update of the screen from the card (see sd_tools.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include "sd_tools.hpp"

#include <sys/stat.h>

#include <cstdint>
#include <cstdio>
#include <ctime>
#include <mutex>

#include "config_backup.hpp"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "log_buffer.hpp"
#include "ota.hpp"
#include "sd_card.hpp"
#include "sd_path.hpp"
#include "update_check.hpp"

namespace armor::solarhmi::sdtools {
namespace {

const char* TAG = "sdtools";
constexpr std::size_t kMaxSignature = 4096;

std::mutex g_lock;
std::string g_result;    // under g_lock
std::string g_install;   // under g_lock: the image the task installs

std::string full(const std::string& name) { return std::string(sd::kRoot) + name; }

bool ends_with(const std::string& text, const char* tail) {
  const std::string end(tail);
  return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}

bool write_file(const std::string& path, const std::string& text) {
  std::FILE* file = std::fopen(full(path).c_str(), "wb");
  if (file == nullptr) return false;
  const bool good = text.empty() || std::fwrite(text.data(), 1, text.size(), file) == text.size();
  return std::fclose(file) == 0 && good;
}

// The name of a new folder: the local time when the clock is set, else the time since start (the folder is never one that exists).
std::string new_folder() {
  char name[40];
  const std::time_t now = std::time(nullptr);
  std::tm local {};
  if (localtime_r(&now, &local) != nullptr && local.tm_year >= 124) std::strftime(name, sizeof name, "%Y%m%d-%H%M%S", &local);
  else std::snprintf(name, sizeof name, "up-%lld", static_cast<long long>(esp_timer_get_time() / 1000000));
  std::string folder = std::string(kExportFolder) + "/" + name;
  struct stat info {};
  for (int i = 2; stat(full(folder).c_str(), &info) == 0 && i < 100; ++i) folder = std::string(kExportFolder) + "/" + name + "-" + std::to_string(i);
  return folder;
}

// The signature kept next to an image; "" when it is missing, empty or too large.
std::string signature_of(const std::string& path) {
  std::FILE* file = std::fopen(full(path + ".sig2").c_str(), "rb");
  if (file == nullptr) return "";
  std::string text;
  char piece[512];
  std::size_t got = 0;
  while (text.size() <= kMaxSignature && (got = std::fread(piece, 1, sizeof piece, file)) > 0) text.append(piece, got);
  std::fclose(file);
  while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' ')) text.pop_back();
  return text.size() > kMaxSignature ? "" : text;
}

std::string run_install(const std::string& path) {
  if (!update_check::begin_upload()) return "busy";
  std::string error;
  {
    const std::unique_lock<std::mutex> files = sd::lock();   // the card stays with the install until the image is written
    struct stat info {};
    const std::string signature = sd::ready() ? signature_of(path) : "";
    std::FILE* file = nullptr;
    if (!sd::ready()) error = "no_card";
    else if (signature.empty()) error = "no_signature";
    else if (stat(full(path).c_str(), &info) != 0 || !S_ISREG(info.st_mode) || info.st_size <= 0) error = "no_file";
    else if ((file = std::fopen(full(path).c_str(), "rb")) == nullptr) error = "no_file";
    if (error.empty()) {
      error = ota::install_upload(static_cast<std::size_t>(info.st_size), signature, [file](char* buffer, std::size_t size) {
        const std::size_t got = std::fread(buffer, 1, size, file);
        return got > 0 ? static_cast<int>(got) : -1;   // the end of the file or an error of the card: the install stops as a cut
      });
    }
    if (file != nullptr) std::fclose(file);
  }
  update_check::end_upload(error);
  return error;
}

void install_task(void*) {
  std::string path;
  {
    std::lock_guard<std::mutex> guard(g_lock);
    path = g_install;
  }
  ESP_LOGI(TAG, "installing the screen from the card: %s", path.c_str());
  const std::string error = run_install(path);
  {
    std::lock_guard<std::mutex> guard(g_lock);
    g_result = error.empty() ? "done" : error;
  }
  if (error.empty()) {
    ESP_LOGW(TAG, "the image from the card is set to start: restarting");
    vTaskDelay(pdMS_TO_TICKS(2500));
    esp_restart();
  }
  ESP_LOGW(TAG, "the image from the card was not installed: %s", error.c_str());
  vTaskDelete(nullptr);
}

}  // namespace

std::string export_to_card(const PanelConfig& config, std::string& folder) {
  folder.clear();
  std::uint8_t salt[backup::kSaltBytes];
  std::uint8_t nonce[seal::kNonceBytes];
  esp_fill_random(salt, sizeof salt);
  esp_fill_random(nonce, sizeof nonce);
  const std::string settings = backup::save(config, "", salt, nonce);   // no passphrase: no password goes in
  std::uint32_t next = 0;
  const std::string log = logbuf::read(0, next);                        // without passwords
  const std::unique_lock<std::mutex> files = sd::lock();
  if (!sd::ready()) return "no_card";
  mkdir(full(kExportFolder).c_str(), 0775);
  const std::string where = new_folder();
  if (mkdir(full(where).c_str(), 0775) != 0) return "mkdir";
  const bool good = !settings.empty() && write_file(where + "/settings.json", settings) && write_file(where + "/log.txt", log);
  sd::refresh_space();
  if (!good) return "write";
  folder = where;
  ESP_LOGI(TAG, "settings and log exported to %s", where.c_str());
  return "";
}

bool installable(const std::string& path) {
  if (!sdpath::clean(path) || !ends_with(path, ".bin")) return false;
  const std::unique_lock<std::mutex> files = sd::lock();
  struct stat info {};
  return sd::ready() && stat(full(path + ".sig2").c_str(), &info) == 0 && S_ISREG(info.st_mode);
}

std::string install_from_card(const std::string& path) {
  if (!sdpath::clean(path) || !ends_with(path, ".bin")) return "not_an_image";
  {
    std::lock_guard<std::mutex> guard(g_lock);
    if (g_result == "installing") return "busy";
    g_install = path;
    g_result = "installing";
  }
  if (xTaskCreate(install_task, "sd-install", 8192, nullptr, 3, nullptr) != pdPASS) {
    std::lock_guard<std::mutex> guard(g_lock);
    g_result = "no_memory";
    return "no_memory";
  }
  return "";
}

std::string install_result() {
  std::lock_guard<std::mutex> guard(g_lock);
  return g_result;
}

}  // namespace armor::solarhmi::sdtools
