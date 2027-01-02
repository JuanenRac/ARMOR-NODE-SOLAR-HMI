// ARMOR-NODE-SOLAR-HMI - the file manager over the microSD card (see web_files.hpp). Files are only listed, copied, renamed and deleted: nothing on the card is ever run or served as
// a page. A folder with something inside is deleted only with the confirmation that says so, an upload never replaces a file, and a piece is written only where the one before ended. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "web_files.hpp"

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <memory>

#include "body_guard.hpp"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "json.hpp"
#include "sd_card.hpp"
#include "sd_path.hpp"
#include "sd_stream.hpp"
#include "sd_tools.hpp"

namespace armor::solarhmi::web::files {
namespace {

constexpr std::size_t kBuffer = 4096;
constexpr std::size_t kMaxPiece = 256 * 1024;
constexpr std::uint32_t kMaxFile = 0x7FFFFFFFu;   // 2 GB
constexpr int kMaxEntries = 300;

struct FreeMemory {
  void operator()(char* memory) const { heap_caps_free(memory); }
};
using Buffer = std::unique_ptr<char, FreeMemory>;
Buffer buffer() { return Buffer(static_cast<char*>(heap_caps_malloc(kBuffer, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT))); }

Answer fail(int status, const char* code) { return {status, error_json(code)}; }
Answer done() { return {200, "{\"ok\":true}"}; }

std::string full(const std::string& path) { return std::string(sd::kRoot) + (path == "/" ? std::string() : path); }

bool asked_path(const char* uri, std::string& path) { return sdpath::query(uri, "path", path) && sdpath::clean(path); }

bool exists(const std::string& name, struct stat& info) { return stat(name.c_str(), &info) == 0; }

}  // namespace

Answer list(const char* uri) {
  std::string path;
  if (!asked_path(uri, path)) return fail(400, "bad_path");
  const auto held = sd::lock();
  if (!sd::ready()) {
    sd::ask();   // the card is looked for once (at most every few seconds), never in a loop
    return fail(409, "no_card");
  }
  DIR* folder = opendir(full(path).c_str());
  if (folder == nullptr) return fail(404, "not_found");
  sd::refresh_space();
  const sd::Status status = sd::status();
  json::Writer w;
  w.begin_object().field("path", path).field("total", static_cast<long long>(status.total)).field("free", static_cast<long long>(status.free)).key("entries").begin_array();
  int count = 0;
  bool more = false;
  while (const dirent* entry = readdir(folder)) {
    const std::string name = entry->d_name;
    if (!sdpath::name_ok(name)) continue;
    if (count == kMaxEntries) {
      more = true;
      break;
    }
    struct stat info {};
    if (!exists(full(path) + "/" + name, info)) continue;
    const bool is_folder = S_ISDIR(info.st_mode);
    w.begin_object().field("name", name).field("folder", is_folder).field("size", static_cast<long long>(is_folder ? 0 : info.st_size)).end_object();
    ++count;
  }
  closedir(folder);
  w.end_array().field("more", more).end_object();
  return {200, w.str()};
}

esp_err_t download(httpd_req_t* request, void (*common)(httpd_req_t*)) {
  const auto refuse = [request, common](const char* status, const char* code) {
    common(request);
    httpd_resp_set_status(request, status);
    httpd_resp_set_type(request, "application/json");
    const std::string body = error_json(code);
    return httpd_resp_send(request, body.c_str(), static_cast<ssize_t>(body.size()));
  };
  std::string path;
  if (!asked_path(request->uri, path) || path == "/") return refuse("400 Bad Request", "bad_path");
  auto held = sd::lock();   // let go before the first piece travels
  if (!sd::ready()) return refuse("409 Conflict", "no_card");
  struct stat info {};
  if (!exists(full(path), info) || S_ISDIR(info.st_mode)) return refuse("404 Not Found", "not_found");
  const Buffer piece = buffer();
  std::FILE* file = piece ? std::fopen(full(path).c_str(), "rb") : nullptr;
  if (file == nullptr) return refuse("500 Internal Server Error", "failed");
  common(request);
  httpd_resp_set_type(request, "application/octet-stream");
  httpd_resp_set_hdr(request, "Content-Disposition", "attachment");
  httpd_resp_set_hdr(request, "Cache-Control", "no-store");
  sd::stream_open();
  held.unlock();
  esp_err_t result = ESP_OK;
  sdstream::pieces(
      kBuffer, [] { return sd::lock(); }, [&] { return std::fread(piece.get(), 1, kBuffer, file); },
      [&](std::size_t got) {
        result = httpd_resp_send_chunk(request, piece.get(), static_cast<ssize_t>(got));
        return result == ESP_OK;
      });
  held.lock();
  if (std::ferror(file) != 0) {   // a card pulled out: the connection is cut, so that half a file is not taken as whole
    result = ESP_FAIL;
    sd::failed();
  }
  std::fclose(file);
  sd::stream_close();
  return result == ESP_OK ? httpd_resp_send_chunk(request, nullptr, 0) : ESP_FAIL;
}

Answer upload(httpd_req_t* request) {
  std::string path, at_text, last_text;
  std::uint32_t at = 0;
  if (!asked_path(request->uri, path) || path == "/" || !sdpath::query(request->uri, "at", at_text) || !sdpath::number(at_text, at) || !sdpath::query(request->uri, "last", last_text))
    return fail(400, "bad_path");
  const std::size_t size = request->content_len;
  if (size > kMaxPiece || at > kMaxFile - size) return fail(413, "too_large");
  const auto held = sd::lock();
  if (!sd::ready()) return fail(409, "no_card");
  const std::string target = full(path), part = target + sdpath::kPartSuffix;
  struct stat info {};
  if (exists(target, info)) return fail(409, "exists");
  const long long there = exists(part, info) ? static_cast<long long>(info.st_size) : 0;
  if (at != 0 && there != static_cast<long long>(at)) return fail(409, "wrong_offset");
  const Buffer piece = buffer();
  std::FILE* file = piece ? std::fopen(part.c_str(), at == 0 ? "wb" : "ab") : nullptr;
  if (file == nullptr) return fail(500, "write_failed");
  armor::bodyguard::BodyClock pace(esp_timer_get_time(), armor::bodyguard::upload_total_us(size));
  std::size_t left = size;
  bool good = true;
  while (good && left > 0 && !pace.over(esp_timer_get_time())) {
    const int got = httpd_req_recv(request, piece.get(), left < kBuffer ? left : kBuffer);
    if (got == HTTPD_SOCK_ERR_TIMEOUT && !pace.stalled(esp_timer_get_time())) continue;
    if (got <= 0) break;
    pace.got_data(esp_timer_get_time());
    good = std::fwrite(piece.get(), 1, static_cast<std::size_t>(got), file) == static_cast<std::size_t>(got);
    if (!good && errno != ENOSPC) sd::failed();
    left -= static_cast<std::size_t>(got);
  }
  good = std::fclose(file) == 0 && good;
  if (!good || left != 0) {
    unlink(part.c_str());   // a cut upload leaves nothing behind
    return good ? fail(408, "cut") : fail(507, "write_failed");
  }
  if (last_text == "1" && std::rename(part.c_str(), target.c_str()) != 0) return fail(500, "write_failed");
  sd::refresh_space();
  return done();
}

Answer change(Route route, const std::string& body) {
  json::Value document;
  if (!json::parse(body, document) || !document.is_object()) return fail(400, "invalid");
  const std::string path = document.string_or("path", ""), to = document.string_or("to", "");
  if (!sdpath::clean(path) || path == "/") return fail(400, "bad_path");
  const std::string confirm = document.string_or("confirm", "");
  if (route == Route::kSdDelete && confirm != "DELETE" && confirm != "DELETE_ALL") return fail(400, "confirm_required");
  // a folder with everything inside: its own confirmation (core/sd_remove.hpp takes the card itself)
  if (route == Route::kSdDelete && confirm == "DELETE_ALL") {
    const std::string error = sdtools::remove_now(path);
    if (error.empty()) return done();
    return fail(error == "not_found" ? 404 : error == "no_card" || error == "busy" ? 409 : 500, error == "not_found" || error == "no_card" || error == "too_many" || error == "busy" ? error.c_str() : "write_failed");
  }
  if (route == Route::kSdRename && (!sdpath::clean(to) || to == "/" || sdpath::inside(path, to))) return fail(400, "bad_path");
  const auto held = sd::lock();
  if (!sd::ready()) return fail(409, "no_card");
  if (route != Route::kSdMkdir && sd::streaming()) return fail(409, "busy");   // a file is open for a download
  struct stat info {};
  if (route == Route::kSdMkdir) {
    if (exists(full(path), info)) return fail(409, "exists");
    if (mkdir(full(path).c_str(), 0775) != 0) return fail(500, "write_failed");
  } else if (route == Route::kSdRename) {
    if (!exists(full(path), info)) return fail(404, "not_found");
    if (exists(full(to), info)) return fail(409, "exists");
    if (std::rename(full(path).c_str(), full(to).c_str()) != 0) return fail(500, "write_failed");
  } else {
    if (!exists(full(path), info)) return fail(404, "not_found");
    const bool folder = S_ISDIR(info.st_mode);
    if ((folder ? rmdir(full(path).c_str()) : unlink(full(path).c_str())) != 0) return folder ? fail(409, "not_empty") : fail(500, "write_failed");
  }
  sd::refresh_space();
  return done();
}

}  // namespace armor::solarhmi::web::files
