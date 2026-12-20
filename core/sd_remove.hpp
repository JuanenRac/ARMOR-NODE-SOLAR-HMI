// ARMOR-NODE-SOLAR-HMI - deleting a file or a folder of the microSD card with everything inside it (the screen and the web page of files). No hardware: `Card` gives the three
// operations on a path of the card, so that the walk is tried on the computer.
//   bool list(const std::string& folder, std::vector<std::pair<std::string, bool>>& entries);   // name, is a folder; false when the folder cannot be read
//   bool remove_file(const std::string& path);   bool remove_folder(const std::string& path);   // an empty folder
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "sd_path.hpp"

namespace armor::solarhmi::sdremove {

constexpr std::size_t kMaxRemoved = 2000;   // of one order; what is left is deleted by giving the order again
constexpr std::size_t kMaxLevels = 12;      // folders inside folders, as far as the walk goes

// "" when everything is gone; otherwise a short reason: "bad_path" (the card itself or a path that is not clean), "read", "write", "too_deep" or "too_many".
template <typename Card>
std::string walk(Card& card, const std::string& path, bool folder, std::size_t level, std::size_t& removed) {
  if (removed >= kMaxRemoved) return "too_many";
  if (folder) {
    if (level >= kMaxLevels) return "too_deep";
    // the names are read whole before anything is deleted: a folder of FAT is not changed while it is being read
    std::vector<std::pair<std::string, bool>> entries;
    if (!card.list(path, entries)) return "read";
    for (const auto& entry : entries) {
      if (entry.first.empty() || entry.first == "." || entry.first == ".." || entry.first.find('/') != std::string::npos) continue;
      const std::string error = walk(card, path + "/" + entry.first, entry.second, level + 1, removed);
      if (!error.empty()) return error;
    }
    if (!card.remove_folder(path)) return "write";
  } else if (!card.remove_file(path)) {
    return "write";
  }
  ++removed;
  return "";
}

template <typename Card>
std::string remove_tree(Card& card, const std::string& path, bool folder) {
  if (path == "/" || !sdpath::clean(path)) return "bad_path";
  std::size_t removed = 0;
  return walk(card, path, folder, 0, removed);
}

}  // namespace armor::solarhmi::sdremove
