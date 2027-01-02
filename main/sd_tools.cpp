// ARMOR-NODE-SOLAR-HMI - the settings and the log exported to the microSD card, and an update of the screen from the card (see sd_tools.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "sd_tools.hpp"

#include <cerrno>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdint>
#include <cstdio>
#include <ctime>
#include <mutex>

#include "config_backup.hpp"
#include "config_import.hpp"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "log_buffer.hpp"
#include "mbedtls/md.h"
#include "mbedtls/pkcs5.h"
#include "ota.hpp"
#include "sd_card.hpp"
#include "store.hpp"
#include "sd_path.hpp"
#include "sd_remove.hpp"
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

// Written under a name of its own and renamed when it is all on the card (flushed, synced and closed), so that a cut never leaves a half file under the real name: an
// export whose settings file is not there whole is not offered for an import.
bool write_file(const std::string& path, const std::string& text) {
  const std::string part = full(path + ".part");
  std::FILE* file = std::fopen(part.c_str(), "wb");
  if (file == nullptr) return false;
  bool good = text.empty() || std::fwrite(text.data(), 1, text.size(), file) == text.size();
  if (!good && errno != ENOSPC) sd::failed();   // a full card is not a failed card
  good = std::fflush(file) == 0 && good;
  good = fsync(fileno(file)) == 0 && good;
  good = std::fclose(file) == 0 && good;
  if (good) {
    std::remove(full(path).c_str());   // the folder is new: nothing is there, but a rename never replaces on FAT
    good = std::rename(part.c_str(), full(path).c_str()) == 0;
  }
  if (!good) std::remove(part.c_str());
  return good;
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

std::string export_to_card(const PanelConfig& config, std::string_view passphrase, std::string& folder) {
  folder.clear();
  const std::string refused = backup::export_refusal(config, passphrase, true);   // a browser is checked for HTTPS before this
  if (!refused.empty()) return refused;
  std::uint8_t salt[backup::kSaltBytes];
  std::uint8_t nonce[seal::kNonceBytes];
  store::random_bytes(salt, sizeof salt);   // with the noise source on, like every key of the screen
  store::random_bytes(nonce, sizeof nonce);
  const std::string settings = backup::save(config, passphrase, salt, nonce, backup::kDefaultIterations, &derive_key);
  const std::string log = logbuf::read_all();                           // all that is kept, without passwords
  const std::unique_lock<std::mutex> files = sd::lock_soon();
  if (!files.owns_lock()) return "busy";
  if (!sd::ready()) return "no_card";
  mkdir(full(kExportFolder).c_str(), 0775);
  const std::string where = new_folder();
  if (mkdir(full(where).c_str(), 0775) != 0) return "mkdir";
  const bool good = !settings.empty() && write_file(where + "/" + restore::kSettingsFile, settings) && write_file(where + "/log.txt", log);
  sd::refresh_space();
  if (!good) return "write";
  folder = where;
  ESP_LOGI(TAG, "settings and log exported to %s", where.c_str());
  return "";
}

std::string list_exports(std::vector<std::string>& folders) {
  folders.clear();
  if (sd::status().state == sd::State::kNoCard) sd::ask();   // a person asked: the card is looked for once, never in a loop
  const std::unique_lock<std::mutex> files = sd::lock_soon();
  if (!files.owns_lock()) return "busy";
  if (!sd::ready()) return "no_card";
  std::vector<std::string> names;
  if (DIR* directory = opendir(full(kExportFolder).c_str()); directory != nullptr) {
    // a folder of an export holds its settings file; the rest of the folder is not looked at
    while (const dirent* entry = readdir(directory)) {
      const std::string name = entry->d_name;
      if (!restore::folder_ok(name) || names.size() >= 200) continue;
      struct stat info {};
      if (stat(full(std::string(kExportFolder) + "/" + name + "/" + restore::kSettingsFile).c_str(), &info) == 0 && S_ISREG(info.st_mode)) names.push_back(name);
    }
    closedir(directory);
  }
  folders = restore::offered(std::move(names));
  ESP_LOGI(TAG, "%u exports of the settings found on the card", static_cast<unsigned>(folders.size()));
  return "";
}

std::string read_export(const std::string& folder, std::string& text) {
  text.clear();
  if (!restore::folder_ok(folder)) return "bad_name";
  if (sd::status().state == sd::State::kNoCard) sd::ask();
  const std::unique_lock<std::mutex> files = sd::lock_soon();
  if (!files.owns_lock()) return "busy";
  if (!sd::ready()) return "no_card";
  const std::string path = full(std::string(kExportFolder) + "/" + folder + "/" + restore::kSettingsFile);
  struct stat info {};
  if (stat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode)) return "no_file";
  if (info.st_size <= 0 || static_cast<std::size_t>(info.st_size) > backup::kMaxFile) return "too_large";
  std::FILE* file = std::fopen(path.c_str(), "rb");
  if (file == nullptr) return "no_file";
  text.resize(static_cast<std::size_t>(info.st_size));
  const bool good = std::fread(text.data(), 1, text.size(), file) == text.size();
  std::fclose(file);
  if (!good) {
    sd::failed();
    text.clear();
    return "no_file";
  }
  return "";
}

hash::Digest derive_key(std::string_view passphrase, const std::uint8_t* salt, std::size_t salt_size, std::uint32_t iterations) {
  const UBaseType_t priority = uxTaskPriorityGet(nullptr);
  vTaskPrioritySet(nullptr, tskIDLE_PRIORITY);   // shares its core with the idle task while the rounds run
  hash::Digest out{};
  const int failed = mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA256, reinterpret_cast<const unsigned char*>(passphrase.data()), passphrase.size(), salt, salt_size, iterations,
                                                   out.size(), out.data());
  if (failed != 0) out = pbkdf2_block(passphrase, salt, salt_size, iterations);   // the same result without the hardware
  vTaskPrioritySet(nullptr, priority);
  return out;
}

namespace {

std::string g_remove;          // under g_lock: what the task deletes
std::string g_remove_result;   // under g_lock

struct CardFiles {
  bool list(const std::string& folder, std::vector<std::pair<std::string, bool>>& entries) {
    DIR* directory = opendir(full(folder).c_str());
    if (directory == nullptr) return false;
    while (const dirent* entry = readdir(directory)) {
      bool is_folder = entry->d_type == DT_DIR;
      struct stat info {};
      if (!is_folder && stat(full(folder + "/" + entry->d_name).c_str(), &info) == 0) is_folder = S_ISDIR(info.st_mode);
      entries.emplace_back(entry->d_name, is_folder);
      if (entries.size() > sdremove::kMaxRemoved) break;
    }
    closedir(directory);
    return true;
  }
  bool remove_file(const std::string& path) { return unlink(full(path).c_str()) == 0; }
  bool remove_folder(const std::string& path) { return rmdir(full(path).c_str()) == 0; }
};

void remove_task(void*) {
  std::string path;
  {
    std::lock_guard<std::mutex> guard(g_lock);
    path = g_remove;
  }
  const std::string error = remove_now(path);
  {
    std::lock_guard<std::mutex> guard(g_lock);
    g_remove_result = error.empty() ? "done" : error;
  }
  vTaskDelete(nullptr);
}

}  // namespace

std::string list_entries(const std::string& folder, std::vector<Entry>& entries, bool& more) {
  entries.clear();
  more = false;
  if (!folder.empty() && !sdpath::clean(folder)) return "bad_path";
  if (sd::status().state == sd::State::kNoCard) sd::ask();   // a person asked: the card is looked for once
  const std::unique_lock<std::mutex> files = sd::lock_soon();
  if (!files.owns_lock()) return "busy";
  if (!sd::ready()) return "no_card";
  CardFiles card;
  std::vector<std::pair<std::string, bool>> all;
  if (!card.list(folder, all)) return "read";
  for (const bool folders : {true, false})
    for (const auto& entry : all) {
      if (entry.second != folders || !sdpath::name_ok(entry.first)) continue;
      if (entries.size() == kMaxShown) {
        more = true;
        break;
      }
      entries.push_back({entry.first, entry.second});
    }
  return "";
}

std::string remove_now(const std::string& path) {
  if (path == "/" || !sdpath::clean(path)) return "bad_path";
  const std::unique_lock<std::mutex> files = sd::lock();
  if (!sd::ready()) return "no_card";
  if (sd::streaming()) return "busy";   // a file is open for a download
  struct stat info {};
  if (stat(full(path).c_str(), &info) != 0) return "not_found";
  CardFiles card;
  const std::string error = sdremove::remove_tree(card, path, S_ISDIR(info.st_mode));
  sd::refresh_space();
  ESP_LOGI(TAG, "delete from the card: %s", error.empty() ? "done" : error.c_str());
  return error;
}

std::string remove_begin(const std::string& path) {
  {
    std::lock_guard<std::mutex> guard(g_lock);
    if (g_remove_result == "removing") return "busy";
    g_remove = path;
    g_remove_result = "removing";
  }
  if (xTaskCreate(remove_task, "sd-remove", 6144, nullptr, 3, nullptr) != pdPASS) {
    std::lock_guard<std::mutex> guard(g_lock);
    g_remove_result = "no_memory";
    return "no_memory";
  }
  return "";
}

std::string remove_result() {
  std::lock_guard<std::mutex> guard(g_lock);
  return g_remove_result;
}

bool installable(const std::string& path) {
  if (!sdpath::clean(path) || !ends_with(path, ".bin")) return false;
  const std::unique_lock<std::mutex> files = sd::lock_soon();
  if (!files.owns_lock()) return false;
  struct stat info {};
  return sd::ready() && stat(full(path + ".sig2").c_str(), &info) == 0 && S_ISREG(info.st_mode);
}

std::string list_images(std::vector<std::string>& paths) {
  paths.clear();
  if (sd::status().state == sd::State::kNoCard) sd::ask();   // a person asked: the card is looked for once
  const std::unique_lock<std::mutex> files = sd::lock_soon();
  if (!files.owns_lock()) return "busy";
  if (!sd::ready()) return "no_card";
  for (const std::string& folder : {std::string(kImageFolder), std::string()}) {
    DIR* directory = opendir(full(folder.empty() ? std::string("/") : folder).c_str());
    if (directory == nullptr) continue;
    int seen = 0;
    while (const dirent* entry = readdir(directory)) {
      if (++seen > 400 || paths.size() >= kMaxImages) break;
      const std::string path = folder + "/" + entry->d_name;
      struct stat info {};
      if (sdpath::clean(path) && ends_with(path, ".bin") && stat(full(path + ".sig2").c_str(), &info) == 0 && S_ISREG(info.st_mode)) paths.push_back(path);
    }
    closedir(directory);
  }
  return "";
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
