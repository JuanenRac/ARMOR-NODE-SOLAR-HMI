// ARMOR-NODE-SOLAR-HMI - the paths of the file manager of the microSD card: what a browser asks for is taken only when it cannot leave the card and FAT can hold it. Nothing is
// repaired: a path that is not clean is refused as a whole. No hardware.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace armor::solarhmi::sdpath {

constexpr std::size_t kMaxName = 96, kMaxPath = 240, kMaxDepth = 8;
constexpr const char* kPartSuffix = ".part";   // an upload is written under this name and renamed when its last piece has arrived

// One name of a file or folder.
inline bool name_ok(std::string_view name) {
  if (name.empty() || name.size() > kMaxName || name == "." || name == "..") return false;
  if (name.back() == '.' || name.back() == ' ' || name.front() == ' ') return false;   // FAT drops them: two names would be one file
  for (const char c : name) {
    const auto byte = static_cast<unsigned char>(c);
    if (byte < 0x20 || byte == 0x7F || std::string_view("/\\:*?\"<>|").find(c) != std::string_view::npos) return false;
  }
  return true;
}

// "/" (the card itself) or "/name/name": no empty name, no "." nor "..", no end slash.
inline bool clean(std::string_view path) {
  if (path == "/") return true;
  if (path.empty() || path.front() != '/' || path.size() > kMaxPath) return false;
  std::size_t at = 1, depth = 0;
  while (true) {
    const std::size_t end = path.find('/', at);
    if (!name_ok(path.substr(at, end == std::string_view::npos ? std::string_view::npos : end - at))) return false;
    if (++depth > kMaxDepth) return false;
    if (end == std::string_view::npos) return true;
    at = end + 1;
  }
}

// Whether `inner` is `folder` itself or inside it (a folder is never moved into itself). FAT does not tell capitals apart.
inline bool inside(std::string_view folder, std::string_view inner) {
  if (inner.size() < folder.size()) return false;
  const auto low = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
  for (std::size_t i = 0; i < folder.size(); ++i)
    if (low(folder[i]) != low(inner[i])) return false;
  return inner.size() == folder.size() || inner[folder.size()] == '/' || folder == "/";
}

// %XX and "+" of a query; false for a broken escape or a zero byte.
inline bool decode(std::string_view text, std::string& out) {
  const auto hex = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
  out.clear();
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '%') {
      if (i + 2 >= text.size() || hex(text[i + 1]) < 0 || hex(text[i + 2]) < 0) return false;
      const int byte = hex(text[i + 1]) * 16 + hex(text[i + 2]);
      if (byte == 0) return false;
      out += static_cast<char>(byte);
      i += 2;
    } else {
      out += text[i] == '+' ? ' ' : text[i];
    }
  }
  return true;
}

// The decoded value of `name` in the query of an address; false when it is not there or cannot be decoded.
inline bool query(std::string_view uri, std::string_view name, std::string& out) {
  std::size_t at = uri.find('?');
  while (at != std::string_view::npos) {
    ++at;
    const std::size_t end = uri.find('&', at);
    const std::string_view pair = uri.substr(at, end == std::string_view::npos ? std::string_view::npos : end - at);
    if (pair.size() > name.size() && pair.substr(0, name.size()) == name && pair[name.size()] == '=') return decode(pair.substr(name.size() + 1), out);
    at = end;
  }
  return false;
}

inline bool number(std::string_view text, std::uint32_t& out) {
  if (text.empty() || text.size() > 10) return false;
  std::uint64_t value = 0;
  for (const char c : text) {
    if (c < '0' || c > '9') return false;
    value = value * 10 + static_cast<std::uint64_t>(c - '0');
  }
  if (value > 0xFFFFFFFFu) return false;
  out = static_cast<std::uint32_t>(value);
  return true;
}

}  // namespace armor::solarhmi::sdpath
