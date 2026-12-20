// ARMOR-NODE-SOLAR-HMI - the last kilobytes of the log, so that the web pages can show what the serial console would. A password that a line carries (the one of the rescue network is
// written on the console on purpose) is never given to a browser. Pure: tested on a computer; main/log_buffer.cpp feeds it.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace armor::solarhmi::logring {

// What follows "password " up to the next ';' or the end of the line becomes "***".
inline std::string without_passwords(std::string text) {
  constexpr std::string_view mark = "password ";
  std::size_t at = 0;
  while ((at = text.find(mark, at)) != std::string::npos) {
    const std::size_t from = at + mark.size();
    std::size_t to = from;
    while (to < text.size() && text[to] != ';' && text[to] != '\n') ++to;
    text.replace(from, to - from, "***");
    at = from + 3;
  }
  return text;
}

template <std::size_t Size>
class Ring {
 public:
  void append(const char* text, std::size_t length) {
    for (std::size_t i = 0; i < length; ++i) bytes_[(total_ + i) % Size] = text[i];
    total_ += static_cast<std::uint32_t>(length);
  }

  // The text written since position `from`, at most `most` bytes; `next` is the position to ask from. What the ring has lost starts at a whole line.
  std::string read(std::uint32_t from, std::uint32_t& next, std::size_t most) const {
    std::uint32_t begin = from > total_ ? 0 : from;   // a position from before a restart starts again
    bool cut = false;
    if (total_ - begin > Size) { begin = total_ - static_cast<std::uint32_t>(Size); cut = true; }
    if (total_ - begin > most) { begin = total_ - static_cast<std::uint32_t>(most); cut = true; }
    std::string out;
    out.reserve(total_ - begin);
    for (std::uint32_t p = begin; p < total_; ++p) out += bytes_[p % Size];
    next = total_;
    if (cut) {   // half a line could be the end of a password with nothing to recognise it by
      const std::size_t end = out.find('\n');
      out.erase(0, end == std::string::npos ? out.size() : end + 1);
    }
    return out;
  }

 private:
  char bytes_[Size] = {};
  std::uint32_t total_ = 0;
};

}  // namespace armor::solarhmi::logring
