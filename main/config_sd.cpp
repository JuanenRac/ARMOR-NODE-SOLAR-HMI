// ARMOR-NODE-SOLAR-HMI - the files of the settings on the microSD card (see config_sd.hpp). NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include "config_sd.hpp"

#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "config_backup.hpp"
#include "esp_random.h"
#include "sd_card.hpp"

namespace armor::solarhmi::configsd {
namespace {

constexpr std::size_t kMostFiles = 20;
std::string folder() { return std::string(sd::kRoot) + "/settings"; }

}  // namespace

bool ready() { return sd::status().state == sd::State::kReady; }

std::vector<std::string> list() {
  std::vector<std::string> out;
  const auto held = sd::lock();
  if (!sd::ready()) return out;
  DIR* directory = opendir(folder().c_str());
  if (directory == nullptr) return out;
  while (const dirent* entry = readdir(directory)) {
    if (out.size() >= kMostFiles) break;
    if (backup::file_name_ok(entry->d_name)) out.emplace_back(entry->d_name);
  }
  closedir(directory);
  std::sort(out.begin(), out.end());
  return out;
}

std::string save(const PanelConfig& config, const std::string& passphrase) {
  if (!passphrase.empty() && !backup::passphrase_usable(passphrase)) return "short_passphrase";
  std::uint8_t salt[backup::kSaltBytes];
  std::uint8_t nonce[seal::kNonceBytes];
  esp_fill_random(salt, sizeof salt);   // new for every file
  esp_fill_random(nonce, sizeof nonce);
  const std::string text = backup::save(config, passphrase, salt, nonce);
  if (text.empty()) return "write";
  const auto held = sd::lock();
  if (!sd::ready()) return "card";
  mkdir(folder().c_str(), 0777);   // already there is fine
  for (int number = 1; number <= static_cast<int>(kMostFiles); ++number) {
    const std::string path = folder() + "/screen-" + (number < 10 ? "0" : "") + std::to_string(number) + ".json";
    struct stat info {};
    if (stat(path.c_str(), &info) == 0) continue;
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (file == nullptr) return "write";
    bool good = std::fwrite(text.data(), 1, text.size(), file) == text.size();
    good = std::fclose(file) == 0 && good;
    if (!good) std::remove(path.c_str());
    sd::refresh_space();
    return good ? "" : "write";
  }
  return "write";
}

bool read(const std::string& name, std::string& text) {
  text.clear();
  if (!backup::file_name_ok(name)) return false;
  const auto held = sd::lock();
  if (!sd::ready()) return false;
  std::FILE* file = std::fopen((folder() + "/" + name).c_str(), "rb");
  if (file == nullptr) return false;
  char chunk[512];
  std::size_t got = 0;
  while (text.size() <= backup::kMaxFile && (got = std::fread(chunk, 1, sizeof chunk, file)) > 0) text.append(chunk, got);
  std::fclose(file);
  return !text.empty() && text.size() <= backup::kMaxFile;
}

}  // namespace armor::solarhmi::configsd
