// ARMOR-NODE-SOLAR-HMI - the firmware files of the microSD card (see fw_files.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "fw_files.hpp"

#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <ctime>
#include <mutex>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/sha256.h"
#include "sd_card.hpp"
#include "sd_path.hpp"

namespace armor::solarhmi::fwfiles {
namespace {

constexpr const char* TAG = "fwfiles";
constexpr std::size_t kChunk = 4096;
constexpr long kMaxRecord = 1024 * 1024;

std::mutex g_lock;
fw::Reading g_reading;   // under g_lock
std::string g_wanted;    // under g_lock: the file the task reads

std::string full(const std::string& name) { return std::string(sd::kRoot) + name; }

const char* state_name(sd::State state) { return state == sd::State::kReady ? "ready" : state == sd::State::kNoCard ? "no card" : "off"; }

// The offered files of one folder. Every entry is counted and the counts go to the log with the list, so that a list that comes out empty says why
// (no folder, an error of the directory, names that are not offered, sizes that cannot be read).
bool add_folder(const std::string& folder, std::vector<fw::File>& out, std::vector<std::string>& folders) {
  const std::string path = full(folder);
  errno = 0;
  DIR* directory = opendir(path.c_str());
  if (directory == nullptr) {
    ESP_LOGI(TAG, "firmware list: %s cannot be opened (errno %d)", folder.empty() ? "/" : folder.c_str(), errno);
    return false;
  }
  fw::FolderCount count;
  errno = 0;
  while (const dirent* entry = readdir(directory)) {
    bool is_folder = entry->d_type == DT_DIR;
    bool size_known = false;
    std::uint64_t size = 0;
    if (!is_folder) {
      struct stat info {};
      if (stat((path + "/" + entry->d_name).c_str(), &info) == 0) {
        is_folder = S_ISDIR(info.st_mode);
        size_known = S_ISREG(info.st_mode);
        size = static_cast<std::uint64_t>(info.st_size);
      }
    }
    fw::take_entry(folder, entry->d_name, is_folder, size_known, size, out, count, &folders);
    errno = 0;
  }
  const int ended = errno;   // 0 at the end of the folder; an error of the card otherwise
  closedir(directory);
  ESP_LOGI(TAG, "firmware list: %s seen %u (folders %u, not offered %u, size unread %u, over the limit %u), offered %u", folder.empty() ? "/" : folder.c_str(),
           static_cast<unsigned>(count.seen), static_cast<unsigned>(count.folders), static_cast<unsigned>(count.refused), static_cast<unsigned>(count.unreadable),
           static_cast<unsigned>(count.over), static_cast<unsigned>(count.offered));
  if (ended != 0) ESP_LOGW(TAG, "firmware list: reading %s stopped with errno %d", folder.empty() ? "/" : folder.c_str(), ended);
  return true;
}

// The size and SHA-256 of a file of at most 32 MiB; false when it is empty, larger or cannot be read whole.
bool hash_file(const std::string& name, fw::Reading& out) {
  struct stat info {};
  if (stat(full(name).c_str(), &info) != 0 || !S_ISREG(info.st_mode) || info.st_size <= 0 || static_cast<std::uint64_t>(info.st_size) > fw::kMaxFirmware) return false;
  auto* buffer = static_cast<unsigned char*>(heap_caps_malloc(kChunk, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
  std::FILE* file = buffer != nullptr ? std::fopen(full(name).c_str(), "rb") : nullptr;
  bool good = file != nullptr;
  std::uint64_t total = 0;
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);
  while (good) {
    const std::size_t got = std::fread(buffer, 1, kChunk, file);
    if (got == 0) break;
    total += got;
    good = total <= fw::kMaxFirmware;
    mbedtls_sha256_update(&sha, buffer, got);
  }
  if (std::ferror(file) != 0) sd::failed();
  good = good && std::ferror(file) == 0 && total == static_cast<std::uint64_t>(info.st_size);
  unsigned char digest[32];
  mbedtls_sha256_finish(&sha, digest);
  mbedtls_sha256_free(&sha);
  if (file != nullptr) std::fclose(file);
  heap_caps_free(buffer);
  if (!good) return false;
  out.size = total;
  out.sha256.clear();
  for (const unsigned char byte : digest) {
    char two[3];
    std::snprintf(two, sizeof two, "%02x", byte);
    out.sha256 += two;
  }
  return true;
}

void read_description(const std::string& name, fw::Reading& out) {
  for (const std::string& candidate : fw::manifest_names(name)) {
    std::FILE* file = std::fopen(full(candidate).c_str(), "rb");
    if (file == nullptr) continue;
    std::string text;
    char piece[256];
    std::size_t got = 0;
    while (text.size() <= fw::kMaxManifest && (got = std::fread(piece, 1, sizeof piece, file)) > 0) text.append(piece, got);
    std::fclose(file);
    out.description = fw::parse_manifest(text, out.manifest) ? fw::Description::kValid : fw::Description::kBad;
    return;
  }
}

void task(void*) {
  {
    fw::Reading result;
    {
      std::lock_guard<std::mutex> guard(g_lock);
      result.name = g_wanted;
    }
    {
      const std::unique_lock<std::mutex> files = sd::lock();
      if (sd::ready() && sdpath::clean(result.name) && hash_file(result.name, result)) {
        read_description(result.name, result);
        result.phase = fw::Phase::kDone;
      } else {
        result.phase = fw::Phase::kFailed;
      }
    }
    std::lock_guard<std::mutex> guard(g_lock);
    g_reading = std::move(result);
  }   // everything is freed before the task ends itself
  vTaskDelete(nullptr);
}

bool busy() {
  std::lock_guard<std::mutex> guard(g_lock);
  return g_reading.phase == fw::Phase::kReading;
}

}  // namespace

fw::Listing list(const std::string& wanted) {
  fw::Listing out;
  out.folder = fw::folder_ok(wanted) ? wanted : std::string();
  const sd::Status card = sd::status();
  out.state = card.state == sd::State::kOff ? 0 : 1;
  if (card.state == sd::State::kNoCard) sd::ask();   // the page was opened: the card is looked for once, and the page is drawn again when it is mounted
  if (card.state == sd::State::kOff || busy()) {     // the screen never waits for a reading
    ESP_LOGI(TAG, "firmware list: card %s%s", state_name(card.state), busy() ? ", a file is being read" : "");
    return out;
  }
  const std::unique_lock<std::mutex> files = sd::lock_soon();
  if (!files.owns_lock()) {
    out.state = 1;
    out.busy = true;
    return out;
  }
  if (!sd::ready()) {
    ESP_LOGI(TAG, "firmware list: card %s, none mounted", state_name(card.state));
    return out;
  }
  // a mounted card is listed, also when the state shown is a turn behind the task of the card
  ESP_LOGI(TAG, "firmware list: card %s, mounted", state_name(card.state));
  // one folder at a time, like a file explorer: a folder that is gone (the card was changed) falls back to the card itself
  if (!add_folder(out.folder, out.files, out.folders) && !out.folder.empty()) {
    out.folder.clear();
    out.files.clear();
    out.folders.clear();
    add_folder(out.folder, out.files, out.folders);
  }
  const auto low = [](std::string text) {
    for (char& c : text) c = (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
    return text;
  };
  std::sort(out.folders.begin(), out.folders.end(), [&](const std::string& a, const std::string& b) { return low(a) < low(b); });
  std::sort(out.files.begin(), out.files.end(), [&](const fw::File& a, const fw::File& b) { return low(a.name) < low(b.name); });
  out.state = 2;
  return out;
}

void choose(const std::string& name) {
  {
    std::lock_guard<std::mutex> guard(g_lock);
    if (g_reading.phase == fw::Phase::kReading) return;
    g_wanted = name;
    g_reading = fw::Reading{};
    g_reading.name = name;
    g_reading.phase = fw::Phase::kReading;
  }
  if (xTaskCreate(task, "fw-read", 6144, nullptr, 2, nullptr) != pdPASS) {
    std::lock_guard<std::mutex> guard(g_lock);
    g_reading.phase = fw::Phase::kFailed;
  }
}

fw::Reading reading() {
  std::lock_guard<std::mutex> guard(g_lock);
  return g_reading;
}

bool record(const std::string& line) {
  if (busy()) return false;
  const std::unique_lock<std::mutex> files = sd::lock_soon();
  if (!files.owns_lock()) return false;
  if (!sd::ready()) return false;
  const std::string path = full(std::string("/") + fw::kRecordName);
  struct stat info {};
  if (stat(path.c_str(), &info) == 0 && info.st_size > kMaxRecord) return false;
  std::FILE* file = std::fopen(path.c_str(), "ab");
  if (file == nullptr) return false;
  char when[24] = "--";
  const std::time_t now = std::time(nullptr);
  std::tm local {};
  if (localtime_r(&now, &local) != nullptr && local.tm_year >= 124) std::strftime(when, sizeof when, "%Y-%m-%d %H:%M", &local);
  const bool good = std::fprintf(file, "%s %s\n", when, line.c_str()) > 0;
  const bool closed = std::fclose(file) == 0;
  sd::refresh_space();
  return good && closed;
}

}  // namespace armor::solarhmi::fwfiles
