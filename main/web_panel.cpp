// ARMOR-NODE-SOLAR-HMI - the HTTPS server of the web access and, while `web.http` is on, the plain HTTP one with the very same handlers (see web_panel.hpp). Two connections at most on each, for the
// allowed networks only; the buffers of TLS live in the external memory.
// NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include "web_files.hpp"
#include "web_panel.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "admin_sources.hpp"
#include "board_info.hpp"
#include "body_guard.hpp"
#include "crash_report.hpp"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_https_server.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "link.hpp"
#include "log_buffer.hpp"
#include "mbedtls/md.h"
#include "mbedtls/pkcs5.h"
#include "mbedtls/platform.h"
#include "ota.hpp"
#include "push_gate.hpp"
#include "store.hpp"
#include "tester_store.hpp"
#include "tls_cert.hpp"
#include "update_policy.hpp"
#include "web_api.hpp"
#include "web_auth.hpp"
#include "web_data.hpp"
#include "web_history.hpp"

// The files of the pages, inside the image (main/CMakeLists.txt); each ends in a NUL that is not sent.
extern const char index_html_start[] asm("_binary_index_html_gz_start");
extern const char index_html_end[] asm("_binary_index_html_gz_end");
extern const char app_js_start[] asm("_binary_app_js_gz_start");
extern const char app_js_end[] asm("_binary_app_js_gz_end");
extern const char text_js_start[] asm("_binary_text_js_gz_start");
extern const char text_js_end[] asm("_binary_text_js_gz_end");
extern const char style_css_start[] asm("_binary_style_css_gz_start");
extern const char style_css_end[] asm("_binary_style_css_gz_end");

namespace armor::solarhmi::web {
namespace {

constexpr const char* TAG = "solar-web";
constexpr std::uint32_t kInternal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
constexpr std::uint32_t kExternal = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;

std::atomic<unsigned> g_tls_internal{0};   // TLS blocks that the external memory could not give
std::string g_sources, g_language;    // of the settings; written only while no server runs (no password is kept here)
tlscert::Material g_material;         // written only while no server runs
httpd_handle_t g_server = nullptr;         // HTTPS
httpd_handle_t g_plain = nullptr;          // HTTP, only while `web.http` is on
const Scheme kSchemeHttps = Scheme::kHttps;   // what the user context of a registration points to
const Scheme kSchemeHttp = Scheme::kHttp;
std::atomic<State> g_state{State::kOff};
bool g_http_wanted = false;                // as the servers were last started; the main task only
std::int64_t g_tried_us = -1;              // when the last start was tried; the main task only
std::mutex g_account_lock;
auth::UserStore g_account;                  // under g_account_lock
std::atomic<bool> g_end_sessions{false};    // the account changed: the server's task ends the sessions before it answers again
Sources g_pages;                            // written only while no server runs
std::mutex g_gate_lock;                     // there are two server tasks
Gate* g_gate = nullptr;                     // made when a server starts; under g_gate_lock
constexpr unsigned kHashRounds = 10000;

// PBKDF2-HMAC-SHA256, 32 bytes in hexadecimal, as the field nodes do it.
std::string hash_password(std::string_view password, std::string_view salt) {
  std::uint8_t out[32];
  if (mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA256, reinterpret_cast<const unsigned char*>(password.data()), password.size(), reinterpret_cast<const unsigned char*>(salt.data()), salt.size(),
                                    kHashRounds, sizeof out, out) != 0)
    return "";
  return auth::to_hex(out, sizeof out);
}

std::string random_hex(std::size_t bytes) {
  std::uint8_t made[32];
  if (bytes > sizeof made) return "";
  store::random_bytes(made, bytes);
  return auth::to_hex(made, bytes);
}

auth::UserStore account_copy() {
  std::lock_guard<std::mutex> guard(g_account_lock);
  return g_account;
}

std::uint64_t now_ms() { return static_cast<std::uint64_t>(esp_timer_get_time() / 1000); }

std::string header_of(httpd_req_t* request, const char* name) {
  const std::size_t length = httpd_req_get_hdr_value_len(request, name);
  if (length == 0 || length > 1024) return "";
  std::string value(length + 1, '\0');
  if (httpd_req_get_hdr_value_str(request, name, value.data(), value.size()) != ESP_OK) return "";
  value.resize(std::strlen(value.c_str()));
  return value;
}

// Which server the request came to: the user context of the registration says it.
bool secure_of(httpd_req_t* request) { return request->user_ctx == nullptr || *static_cast<const Scheme*>(request->user_ctx) == Scheme::kHttps; }

// What every answer carries. `Connection: close` hands the socket back at once: a browser opens several connections for the four files of the page and only two are served, so a socket kept
// waiting for the next request would make the others fail and leave the page empty.
void common_headers(httpd_req_t* request) {
  httpd_resp_set_hdr(request, "X-Content-Type-Options", "nosniff");
  httpd_resp_set_hdr(request, "X-Frame-Options", "DENY");
  httpd_resp_set_hdr(request, "Referrer-Policy", "no-referrer");
  httpd_resp_set_hdr(request, "Content-Security-Policy", "default-src 'self'; img-src 'self' data:; frame-ancestors 'none'");
  httpd_resp_set_hdr(request, "Connection", "close");
}

// The name of whoever the request is signed in as, or "".
std::string signed_in(httpd_req_t* request) {
  std::lock_guard<std::mutex> guard(g_gate_lock);
  if (g_end_sessions.exchange(false)) g_gate->end_all();
  return g_gate->who(token_of(header_of(request, "Cookie"), secure_of(request)), now_ms());
}

void* tls_calloc(std::size_t count, std::size_t size) {
  void* memory = heap_caps_calloc(count, size, kExternal);
  if (memory != nullptr) return memory;
  g_tls_internal.fetch_add(1);
  return heap_caps_calloc(count, size, kInternal);
}
void tls_free(void* memory) { heap_caps_free(memory); }

// The IPv4 address of the browser, 0 when it cannot be told.
std::uint32_t source_of(httpd_req_t* request) {
  sockaddr_in6 address{};
  socklen_t length = sizeof address;
  if (getpeername(httpd_req_to_sockfd(request), reinterpret_cast<sockaddr*>(&address), &length) != 0) return 0;
  if (address.sin6_family == AF_INET) return ntohl(reinterpret_cast<sockaddr_in*>(&address)->sin_addr.s_addr);
  // an IPv4 address that lwIP reports in its IPv6 form (::ffff:a.b.c.d)
  std::uint32_t word = 0;
  std::memcpy(&word, &address.sin6_addr.s6_addr[12], sizeof word);
  return ntohl(word);
}

esp_err_t send_json(httpd_req_t* request, const char* status, const std::string& body) {
  httpd_resp_set_hdr(request, "Cache-Control", "no-store");
  common_headers(request);
  httpd_resp_set_status(request, status);
  httpd_resp_set_type(request, "application/json");
  return httpd_resp_send(request, body.c_str(), static_cast<ssize_t>(body.size()));
}

// What every request passes first: an allowed network and memory enough. False: it was already answered.
bool admitted(httpd_req_t* request, esp_err_t& answered) {
  if (!adminsrc::allowed(source_of(request), g_sources)) answered = send_json(request, "403 Forbidden", error_json("outside_network"));
  else if (!may_serve(static_cast<std::uint32_t>(heap_caps_get_largest_free_block(kInternal)))) answered = send_json(request, "503 Service Unavailable", error_json("busy"));
  else return true;
  return false;
}

const char* status_line(int status) {
  switch (status) {
    case 200: return "200 OK";
    case 400: return "400 Bad Request";
    case 401: return "401 Unauthorized";
    case 403: return "403 Forbidden";
    case 404: return "404 Not Found";
    case 408: return "408 Request Timeout";
    case 409: return "409 Conflict";
    case 413: return "413 Payload Too Large";
    case 422: return "422 Unprocessable Entity";
    case 429: return "429 Too Many Requests";
    default: return "500 Internal Server Error";
  }
}

// The body of a request, at most `most` bytes. False: it was already answered, or the connection is to be closed (`result`).
// core/body_guard.hpp: fifteen seconds without a byte and a total of 20 s plus 1 s per KB, so a browser that sends a byte now and then does not hold the server.
bool read_body(httpd_req_t* request, std::size_t most, std::string& body, esp_err_t& result) {
  if (request->content_len == 0 || request->content_len > most) {
    result = send_json(request, status_line(413), error_json("too_large"));
    return false;
  }
  body.assign(request->content_len, '\0');
  std::size_t got = 0;
  result = ESP_FAIL;   // a browser that stops sending loses the connection
  armor::bodyguard::BodyClock pace(esp_timer_get_time(), armor::bodyguard::json_total_us(body.size()));
  while (got < body.size()) {
    if (pace.over(esp_timer_get_time())) return false;
    const int n = httpd_req_recv(request, body.data() + got, body.size() - got);
    if (n == HTTPD_SOCK_ERR_TIMEOUT) {
      if (pace.stalled(esp_timer_get_time())) return false;
      continue;
    }
    if (n <= 0) return false;
    pace.got_data(esp_timer_get_time());
    got += static_cast<std::size_t>(n);
  }
  return true;
}

esp_err_t sign_in(httpd_req_t* request, const std::string& body) {
  LoginAnswer answer;
  {
    std::lock_guard<std::mutex> guard(g_gate_lock);
    if (g_end_sessions.exchange(false)) g_gate->end_all();
    answer = g_gate->login(account_copy(), source_of(request), body, random_hex(32), now_ms(), hash_password);
  }
  ESP_LOGI(TAG, "sign-in %s, server stack left %u", answer.status == 200 ? "accepted" : "refused", static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
  if (answer.status != 200) return send_json(request, status_line(answer.status), wait_json(answer));
  const std::string cookie = cookie_value(answer.token, kCookieSeconds, secure_of(request));
  httpd_resp_set_hdr(request, "Set-Cookie", cookie.c_str());
  return send_json(request, status_line(200), "{\"ok\":true}");
}

// A new password of the web account: the current one is asked again, with the same waits after wrong ones as a sign-in.
esp_err_t change_password(httpd_req_t* request, const std::string& user, const std::string& body) {
  json::Value document;
  if (!json::parse(body, document) || !document.is_object()) return send_json(request, status_line(400), error_json("invalid"));
  json::Writer check;
  check.begin_object().field("user", user).field("password", document.string_or("current", "")).end_object();
  LoginAnswer answer;
  {
    std::lock_guard<std::mutex> guard(g_gate_lock);
    answer = g_gate->login(account_copy(), source_of(request), check.str(), random_hex(32), now_ms(), hash_password);
    if (answer.status == 200) g_gate->logout(answer.token);
  }
  if (answer.status == 401) return send_json(request, status_line(403), error_json("wrong_credentials"));
  if (answer.status != 200) return send_json(request, status_line(answer.status), wait_json(answer));
  if (!set_account(user, document.string_or("password", ""))) return send_json(request, status_line(400), error_json("password_refused"));
  return send_json(request, status_line(200), "{\"ok\":true}");
}

// Everything back to the start. Besides the switch of the screen (post_answer) it asks for the word RESET and the current password, with the waits of a sign-in.
esp_err_t factory_reset(httpd_req_t* request, const std::string& user, const std::string& body) {
  json::Value document;
  if (!json::parse(body, document) || !document.is_object() || document.string_or("confirm", "") != "RESET") return send_json(request, status_line(400), error_json("confirm_required"));
  json::Writer check;
  check.begin_object().field("user", user).field("password", document.string_or("current", "")).end_object();
  LoginAnswer answer;
  {
    std::lock_guard<std::mutex> guard(g_gate_lock);
    answer = g_gate->login(account_copy(), source_of(request), check.str(), random_hex(32), now_ms(), hash_password);
    if (answer.status == 200) g_gate->logout(answer.token);
  }
  if (answer.status == 401) return send_json(request, status_line(403), error_json("wrong_credentials"));
  if (answer.status != 200) return send_json(request, status_line(answer.status), wait_json(answer));
  ESP_LOGW(TAG, "factory reset asked by a signed-in browser");
  if (!g_pages.forget()) return send_json(request, status_line(500), error_json("not_saved"));
  const esp_err_t sent = send_json(request, status_line(200), "{\"ok\":true}");
  g_pages.restart();
  return sent;
}

// The update of the radio chip from the image of the card. Besides the switch of the screen (post_answer) it asks for the word RADIO and the current password, with the waits of a
// sign-in, as the factory reset: an order that cuts the Wi-Fi for a minute and restarts the screen. It never starts by itself.
esp_err_t radio_update(httpd_req_t* request, const std::string& user, const std::string& body) {
  if (!g_pages.radio_update) return send_json(request, status_line(404), error_json("not_available"));
  json::Value document;
  if (!json::parse(body, document) || !document.is_object() || document.string_or("confirm", "") != "RADIO") return send_json(request, status_line(400), error_json("confirm_required"));
  json::Writer check;
  check.begin_object().field("user", user).field("password", document.string_or("current", "")).end_object();
  LoginAnswer answer;
  {
    std::lock_guard<std::mutex> guard(g_gate_lock);
    answer = g_gate->login(account_copy(), source_of(request), check.str(), random_hex(32), now_ms(), hash_password);
    if (answer.status == 200) g_gate->logout(answer.token);
  }
  if (answer.status == 401) return send_json(request, status_line(403), error_json("wrong_credentials"));
  if (answer.status != 200) return send_json(request, status_line(answer.status), wait_json(answer));
  const std::string error = g_pages.radio_update();
  if (!error.empty()) return send_json(request, status_line(error == "busy" ? 409 : 422), error_json(error));
  ESP_LOGW(TAG, "an update of the radio chip asked by a signed-in browser");
  return send_json(request, status_line(200), "{\"ok\":true}");
}

// The current password of the signed-in user, with the waits of a sign-in. false: the answer has been sent and is in `answered`.
bool password_confirmed(httpd_req_t* request, const std::string& user, const std::string& password, esp_err_t& answered) {
  json::Writer check;
  check.begin_object().field("user", user).field("password", password).end_object();
  LoginAnswer answer;
  {
    std::lock_guard<std::mutex> guard(g_gate_lock);
    answer = g_gate->login(account_copy(), source_of(request), check.str(), random_hex(32), now_ms(), hash_password);
    if (answer.status == 200) g_gate->logout(answer.token);
  }
  if (answer.status == 200) return true;
  answered = answer.status == 401 ? send_json(request, status_line(403), error_json("wrong_credentials")) : send_json(request, status_line(answer.status), wait_json(answer));
  return false;
}

// Settings and log to a new folder of the card. With a passphrase the passwords go in too, encrypted: only with the switch of the screen on, over HTTPS and with the current
// password, as the file holds what the screen never shows.
esp_err_t export_settings(httpd_req_t* request, const std::string& user, const std::string& body) {
  if (!g_pages.card_export) return send_json(request, status_line(404), error_json("not_found"));
  json::Value document;
  const bool parsed = json::parse(body, document) && document.is_object();
  std::string passphrase = parsed ? document.string_or("passphrase", "") : std::string();
  const std::string refused = backup::export_refusal(g_pages.settings(), passphrase, secure_of(request));
  if (!refused.empty()) return send_json(request, status_line(refused == "short_passphrase" ? 400 : 403), error_json(refused));
  esp_err_t answered = ESP_OK;
  if (!passphrase.empty() && !password_confirmed(request, user, document.string_or("current", ""), answered)) return answered;
  std::string folder;
  const std::string error = g_pages.card_export(passphrase, folder);
  std::fill(passphrase.begin(), passphrase.end(), '\0');
  if (!error.empty()) return send_json(request, status_line(error == "no_card" ? 409 : 500), error_json(error));
  json::Writer w;
  w.begin_object();
  w.field("ok", true);
  w.field("folder", folder);
  w.end_object();
  return send_json(request, status_line(200), w.str());
}

// Settings exported to the card taken back (core/config_import.hpp). The preview says what a file would change; the apply asks besides for the word IMPORT and the current
// password, with the waits of a sign-in (it can replace the server, its account and the passwords at once), reads the file again and takes it only when the token of the
// preview still matches: another file, or settings changed in between, and nothing is applied. A file is taken as a whole or not at all.
esp_err_t import_settings(httpd_req_t* request, const std::string& user, const std::string& body, bool apply) {
  if (!g_pages.import_read || !g_pages.import_preview || !g_pages.import_apply) return send_json(request, status_line(404), error_json("not_available"));
  restore::Request asked = restore::request_of(body);
  if (!asked.valid) return send_json(request, status_line(400), error_json("invalid"));
  const std::string refused = restore::request_refusal(asked, secure_of(request));
  if (!refused.empty()) {
    std::fill(asked.passphrase.begin(), asked.passphrase.end(), '\0');
    return send_json(request, status_line(403), error_json(refused));
  }
  if (apply) {
    json::Value document;
    if (!json::parse(body, document) || !document.is_object() || document.string_or("confirm", "") != "IMPORT") return send_json(request, status_line(400), error_json("confirm_required"));
    esp_err_t answered = ESP_OK;
    if (!password_confirmed(request, user, document.string_or("current", ""), answered)) return answered;
  }
  std::string text = asked.text;
  if (!asked.folder.empty()) {
    const std::string error = g_pages.import_read(asked.folder, text);
    if (!error.empty()) return send_json(request, status_line(error == "no_card" ? 409 : 404), error_json(error));
  }
  const restore::Preview preview = g_pages.import_preview(text, asked.passphrase);
  std::fill(asked.passphrase.begin(), asked.passphrase.end(), '\0');
  ESP_LOGI(TAG, "settings file %s: %s, server stack left %u", apply ? "applied" : "looked at", preview.error.empty() ? "good" : preview.error.c_str(),
           static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
  if (!apply || !preview.error.empty()) return send_json(request, status_line(preview.error.empty() ? 200 : 422), restore::preview_json(preview));
  if (asked.token != preview.token) return send_json(request, status_line(409), error_json("changed"));
  const std::string error = g_pages.import_apply(preview, source_of(request));
  if (!error.empty()) return send_json(request, status_line(error == "changed" ? 409 : error == "would_lock_out" ? 400 : 500), error_json(error));
  ESP_LOGW(TAG, "settings taken from a file by a signed-in browser");
  json::Writer w;
  w.begin_object().field("ok", true).field("restart", preview.restart).end_object();
  const esp_err_t sent = send_json(request, status_line(200), w.str());
  if (preview.restart) g_pages.restart();
  return sent;
}

// The core dump of the last crash holds the memory the screen had, which can include a secret: signed in, changes from the web switched on and over HTTPS only.
esp_err_t send_dump(httpd_req_t* request) {
  if (!g_pages.settings().web_edit) return send_json(request, status_line(403), error_json("edit_off"));
  if (!secure_of(request)) return send_json(request, status_line(403), error_json("https_only"));
  const std::size_t size = board_info::dump_size();
  if (size == 0) return send_json(request, status_line(404), error_json("no_dump"));
  ESP_LOGW(TAG, "the core dump is being downloaded");
  httpd_resp_set_hdr(request, "Cache-Control", "no-store");
  httpd_resp_set_hdr(request, "Content-Disposition", "attachment; filename=\"coredump.bin\"");
  common_headers(request);
  httpd_resp_set_type(request, "application/octet-stream");
  char piece[1024];
  for (std::size_t at = 0; at < size;) {
    const std::size_t now = size - at < sizeof piece ? size - at : sizeof piece;
    if (!board_info::dump_read(at, piece, now) || httpd_resp_send_chunk(request, piece, static_cast<ssize_t>(now)) != ESP_OK) return ESP_FAIL;
    at += now;
  }
  return httpd_resp_send_chunk(request, nullptr, 0);
}

// The thresholds file of the checker: stored only when every line of it is taken.
esp_err_t change_thresholds(httpd_req_t* request, const std::string& body) {
  json::Value document;
  if (!json::parse(body, document) || !document.is_object()) return send_json(request, status_line(400), error_json("invalid"));
  const std::string text = document.string_or("text", "");
  tester::Thresholds thresholds;
  std::vector<std::string> problems;
  if (!tester::load_thresholds(text, thresholds, &problems) || !problems.empty() || !tester::store::save_thresholds_text(text))
    return send_json(request, status_line(400), error_json("refused"));
  return send_json(request, status_line(200), "{\"ok\":true}");
}

// An image of the firmware as the body, its signature in the header X-Armor-Signature (the text of `<image>.sig2`). Signed in and changes allowed: post_answer asked already.
// The same two limits of time as the field nodes (core/body_guard.hpp): a body that stops or trickles does not hold the server.
esp_err_t upload_image(httpd_req_t* request) {
  const std::size_t total = request->content_len;
  if (total < kMinImageBytes) return send_json(request, status_line(422), error_json("image_invalid"));
  armor::bodyguard::BodyClock pace(esp_timer_get_time(), armor::bodyguard::upload_total_us(total));
  const ota::Receive receive = [request, &pace](char* buffer, std::size_t size) -> int {
    if (pace.over(esp_timer_get_time())) return ota::kSlow;
    const int n = httpd_req_recv(request, buffer, size);
    if (n == HTTPD_SOCK_ERR_TIMEOUT) return pace.stalled(esp_timer_get_time()) ? ota::kSlow : 0;
    if (n <= 0) return ota::kCut;
    pace.got_data(esp_timer_get_time());
    return n;
  };
  const std::string error = g_pages.upload(total, header_of(request, "X-Armor-Signature"), receive);
  if (error == "cut") return ESP_FAIL;
  if (!error.empty()) {
    ESP_LOGW(TAG, "an image sent by a browser was not installed: %s", error.c_str());
    const int status = error == "busy" ? 409 : error == "too_big" ? 413 : error == "stalled" ? 408 : error == "ota_begin" || error == "ota_write" || error == "ota_boot" ? 500 : 422;
    return send_json(request, status_line(status), error_json(error));
  }
  const esp_err_t sent = send_json(request, status_line(200), "{\"ok\":true}");
  g_pages.restart();
  return sent;
}

// A firmware image pushed by ARMOR Studio (core/push_gate.hpp): the body is the image, the signature of its manifest is in X-Armor-Signature and the current password of the account in
// X-Armor-Password. It is open only while "Firmware sent from Studio" is on at the screen (not the switch of changes from the web: it is its own, off by default), and asks for what the
// factory reset asks for, a signed-in account and its password with the waits of a sign-in. The image then goes the way of an image sent by a browser (upload_image): the signature of the
// manifest, the SHA-256, the program, the board and a newer version are proved while it is written to the OTHER slot, which is set to start only when all of them hold.
esp_err_t push_image(httpd_req_t* request, const std::string& user) {
  const std::string password = header_of(request, push::kPasswordHeader), signature = header_of(request, push::kSignatureHeader);
  push::Request asked;
  asked.switch_on = g_pages.settings().push_on;
  asked.signed_in = !user.empty();
  asked.password = password;
  asked.signature = signature;
  asked.length = request->content_len;
  const push::Refusal refused = push::admit(asked);
  if (refused != push::Refusal::kNone) {
    ESP_LOGW(TAG, "a firmware image pushed from the web was refused: %s", push::code(refused));
    return send_json(request, status_line(push::status(refused)), error_json(push::code(refused)));
  }
  json::Writer check;
  check.begin_object().field("user", user).field("password", password).end_object();
  LoginAnswer answer;
  {
    std::lock_guard<std::mutex> guard(g_gate_lock);
    answer = g_gate->login(account_copy(), source_of(request), check.str(), random_hex(32), now_ms(), hash_password);
    if (answer.status == 200) g_gate->logout(answer.token);
  }
  if (answer.status == 401) return send_json(request, status_line(403), error_json("wrong_credentials"));
  if (answer.status != 200) return send_json(request, status_line(answer.status), wait_json(answer));
  ESP_LOGW(TAG, "a firmware image is being pushed from the web by a signed-in account");
  return upload_image(request);
}

esp_err_t post_answer(httpd_req_t* request) {
  esp_err_t answered = ESP_OK;
  if (!admitted(request, answered)) return answered;
  // a page of another site cannot add this header, so it cannot sign anybody in or out, nor change anything
  if (header_of(request, "X-Requested-With") != "armor") return send_json(request, status_line(403), error_json("forbidden"));
  const Route route = route_of(request->uri);
  if (route == Route::kLogout) {
    {
      std::lock_guard<std::mutex> guard(g_gate_lock);
      g_gate->logout(token_of(header_of(request, "Cookie"), secure_of(request)));
    }
    const std::string expired = cookie_value("", 0, secure_of(request));
    httpd_resp_set_hdr(request, "Set-Cookie", expired.c_str());
    return send_json(request, status_line(200), "{\"ok\":true}");
  }
  std::string body;
  if (route == Route::kLogin) return read_body(request, kMaxBody, body, answered) ? sign_in(request, body) : answered;
  if (route != Route::kConfig && route != Route::kPassword && route != Route::kRestart && route != Route::kInstall && route != Route::kThresholds && route != Route::kCheckNow &&
      route != Route::kUpload && route != Route::kPush && route != Route::kDumpErase && route != Route::kFactoryReset &&
      route != Route::kSlotSwitch && route != Route::kSlotCopy && route != Route::kSdUpload && route != Route::kSdMkdir && route != Route::kSdRename && route != Route::kSdDelete &&
      route != Route::kSdExport && route != Route::kSdInstall && route != Route::kRadioUpdate && route != Route::kUpdateServer && route != Route::kImportPreview && route != Route::kImportApply &&
      route != Route::kFirmware)
    return send_json(request, status_line(404), error_json("not_found"));
  // every change: signed in, and the switch of the screen (or of the console) on
  const std::string user = signed_in(request);
  if (route == Route::kPush) return push_image(request, user);   // its own switch and its own order of refusals (core/push_gate.hpp)
  if (user.empty()) return send_json(request, status_line(401), error_json("not_signed_in"));
  if (!g_pages.settings().web_edit) return send_json(request, status_line(403), error_json("edit_off"));
  if (route == Route::kUpload) return upload_image(request);   // its body is the image: it is not read into memory
  if (route == Route::kSdUpload) {   // a piece of a file: written to the card as it arrives
    const files::Answer answer = files::upload(request);
    return send_json(request, status_line(answer.status), answer.body);
  }
  const bool importing = route == Route::kImportPreview || route == Route::kImportApply;   // its body may carry a whole settings file
  if (!read_body(request, importing ? kMaxImportBody : kMaxEditBody, body, answered)) return answered;
  if (importing) return import_settings(request, user, body, route == Route::kImportApply);
  if (route == Route::kPassword) return change_password(request, user, body);
  if (route == Route::kFactoryReset) return factory_reset(request, user, body);
  if (route == Route::kRadioUpdate) return radio_update(request, user, body);
  if (route == Route::kFirmware) {   // the card is read and a line is noted; there is no order that sends anything (core/web_firmware.hpp)
    if (!g_pages.firmware_order) return send_json(request, status_line(404), error_json("not_available"));
    const FirmwareAnswer answer = g_pages.firmware_order(body);
    return send_json(request, status_line(answer.status), answer.body);
  }
  if (route == Route::kDumpErase) {
    if (!board_info::dump_erase()) return send_json(request, status_line(404), error_json("no_dump"));
    return send_json(request, status_line(200), "{\"ok\":true}");
  }
  if (route == Route::kThresholds) return change_thresholds(request, body);
  if (route == Route::kSdMkdir || route == Route::kSdRename || route == Route::kSdDelete) {
    const files::Answer answer = files::change(route, body);
    return send_json(request, status_line(answer.status), answer.body);
  }
  if (route == Route::kSdExport) return export_settings(request, user, body);
  if (route == Route::kSdInstall) {
    // the path of an image of the screen on the card and the word typed after the person has said yes
    json::Value document;
    if (!g_pages.card_install || !json::parse(body, document) || !document.is_object() || document.string_or("confirm", "") != "INSTALL")
      return send_json(request, status_line(400), error_json("confirm_required"));
    const std::string error = g_pages.card_install(document.string_or("path", ""));
    if (!error.empty()) return send_json(request, status_line(error == "busy" ? 409 : 422), error_json(error));
    ESP_LOGW(TAG, "an update of the screen from the card asked by a signed-in browser");
    return send_json(request, status_line(200), "{\"ok\":true}");
  }
  if (route == Route::kUpdateServer) {
    // {"look":true}, or {"install":true,"confirm":"INSTALL"} after the person has said yes
    json::Value document;
    if (!json::parse(body, document) || !document.is_object()) return send_json(request, status_line(400), error_json("invalid"));
    const bool install = document.bool_or("install", false);
    if (install && document.string_or("confirm", "") != "INSTALL") return send_json(request, status_line(400), error_json("confirm_required"));
    const auto& order = install ? g_pages.server_install : g_pages.server_look;
    if (!order) return send_json(request, status_line(404), error_json("not_available"));
    if (!order()) return send_json(request, status_line(409), error_json("busy"));
    if (install) ESP_LOGW(TAG, "an update of the screen from the server asked by a signed-in browser");
    return send_json(request, status_line(200), "{\"ok\":true}");
  }
  if (route == Route::kSlotSwitch || route == Route::kSlotCopy) {
    // the word is typed by the page after the person has said yes: a request by mistake changes nothing
    const bool copy = route == Route::kSlotCopy;
    json::Value document;
    if (!json::parse(body, document) || !document.is_object() || document.string_or("confirm", "") != (copy ? "COPY" : "SWITCH")) return send_json(request, status_line(400), error_json("confirm_required"));
    const std::string error = copy ? g_pages.slot_copy() : g_pages.slot_switch();
    if (!error.empty()) return send_json(request, status_line(error == "busy" ? 409 : 422), error_json(error));
    ESP_LOGW(TAG, "%s asked by a signed-in browser", copy ? "a copy of the running image to the other slot" : "a start from the other slot");
    const esp_err_t sent = send_json(request, status_line(200), "{\"ok\":true}");
    if (!copy) g_pages.restart();
    return sent;
  }
  if (route == Route::kConfig) {
    const Change change = g_pages.change(body, source_of(request));
    return send_json(request, status_line(change.status), change_json(change));
  }
  if (route == Route::kCheckNow) {
    if (!g_pages.check()) return send_json(request, status_line(409), error_json("busy"));
    return send_json(request, status_line(200), "{\"ok\":true}");
  }
  if (route == Route::kInstall) {
    if (!g_pages.install()) return send_json(request, status_line(409), error_json("nothing_to_install"));
    return send_json(request, status_line(200), "{\"ok\":true}");
  }
  g_pages.restart();
  return send_json(request, status_line(200), "{\"ok\":true}");
}

// What a refused request left unread of its body is read away with a time limit: the server's own clean-up has none. When the limit passes the connection is closed.
esp_err_t on_post(httpd_req_t* request) {
  const esp_err_t result = post_answer(request);
  if (request->content_len == 0) return result;
  const bool done = armor::bodyguard::drain([request](char* buffer, std::size_t size) { return httpd_req_recv(request, buffer, size); }, [] { return static_cast<std::int64_t>(esp_timer_get_time()); }, HTTPD_SOCK_ERR_TIMEOUT);
  if (done) return result;
  ESP_LOGW(TAG, "a request body was not read to its end in time: the connection is closed");
  return ESP_FAIL;
}

esp_err_t send_file(httpd_req_t* request, int which) {
  struct File { const char* begin; const char* end; const char* type; };
  const File files[] = {{index_html_start, index_html_end, "text/html; charset=utf-8"},
                        {app_js_start, app_js_end, "text/javascript; charset=utf-8"},
                        {text_js_start, text_js_end, "text/javascript; charset=utf-8"},
                        {style_css_start, style_css_end, "text/css; charset=utf-8"}};
  const File& file = files[which];
  httpd_resp_set_hdr(request, "Cache-Control", "no-cache");
  common_headers(request);
  httpd_resp_set_type(request, file.type);
  // the files are carried packed (gzip, see tools/pack_panel.py) and sent as they are: every browser takes the encoding
  httpd_resp_set_hdr(request, "Content-Encoding", "gzip");
  return httpd_resp_send(request, file.begin, static_cast<ssize_t>(file.end - file.begin));
}

// The answer of a page, for somebody signed in.
esp_err_t send_data(httpd_req_t* request, Route route) {
  if (signed_in(request).empty()) return send_json(request, status_line(401), error_json("not_signed_in"));
  std::string body;
  if (route == Route::kHistory) {
    // the link holds one history at a time, shared with the chart page of the screen: what it holds is given when it is the one asked for, otherwise it is asked for
    // and the browser asks again in a moment
    const std::string node = query_value(request->uri, "node"), device = query_value(request->uri, "device");
    const int minutes = history_minutes(request->uri);
    if (node.empty() || device.empty() || minutes == 0) return send_json(request, status_line(400), error_json("bad_request"));
    const HistoryReply reply = net::history_reply();
    const History& held = reply.history;
    const bool same = held.node == node && held.device == device && held.minutes == minutes;
    if (same && !reply.loading) {
      body = history_json(held, reply.failed ? "failed" : "ok");
    } else {
      if (!reply.loading) net::ask_history(node, device, minutes);   // one ask at a time: a page of the screen waiting for its own is let finish
      body = history_json(History{}, "loading");
    }
  } else if (route == Route::kSolar) {
    const net::View view = net::view();
    const std::string asked = language_of(request->uri);
    body = solar_json(view.snapshot, view.link, asked.empty() ? std::string_view(g_language) : std::string_view(asked), g_pages.settings().animations,
                    thresholds_of(g_pages.settings()));
  } else if (route == Route::kNetwork) {
    body = network_json(g_pages.settings(), g_pages.facts());
  } else if (route == Route::kSettings) {
    body = settings_json(g_pages.settings(), g_pages.facts());
  } else if (route == Route::kChecker && net::demo()) {
    body = checker_json("", "", "", "");   // real reports are not mixed with a demonstration
  } else if (route == Route::kChecker) {
    namespace checker = tester::store;
    body = checker_json(checker::load_report_text("battery"), checker::load_report_json("battery"), checker::load_report_text("inverter"), checker::load_report_json("inverter"));
  } else if (route == Route::kConfig) {
    body = config_values_json(g_pages.settings());
  } else if (route == Route::kThresholds) {
    std::string text = tester::store::load_thresholds_text();
    if (text.empty()) text = tester::default_thresholds_json();
    json::Writer w;
    w.begin_object().field("text", text).end_object();
    body = w.str();
  } else if (route == Route::kBoard) {
    body = board_json(g_pages.board());
  } else if (route == Route::kLog) {
    std::uint32_t next = 0;
    const std::string text = logbuf::read(log_from(request->uri), next);
    json::Writer w;
    w.begin_object().field("next", static_cast<long long>(next)).field("text", text).end_object();
    body = w.str();
  } else if (route == Route::kDumpInfo) {
    json::Writer w;
    w.begin_object().field("size", static_cast<long long>(board_info::dump_size())).field("allowed", g_pages.settings().web_edit && secure_of(request)).end_object();
    body = w.str();
  } else {
    body = about_json(g_pages.facts());
  }
  return send_json(request, status_line(200), body);
}

esp_err_t on_get(httpd_req_t* request) {
  esp_err_t answered = ESP_OK;
  if (!admitted(request, answered)) return answered;
  const int file = asset_of(request->uri);
  if (file >= 0) return send_file(request, file);
  const std::string version = esp_app_get_description()->version;
  switch (route_of(request->uri)) {
    case Route::kSession:
      return send_json(request, "200 OK", session_json(version, g_language, signed_in(request), !account_copy().empty(), net::demo()));
    case Route::kStatus: {
      if (signed_in(request).empty()) return send_json(request, status_line(401), error_json("not_signed_in"));
      Status status;
      status.version = version;
      status.uptime_s = esp_timer_get_time() / 1000000;
      status.link = net::last_result();
      status.reset = std::to_string(static_cast<int>(esp_reset_reason()));
      {
        const std::string end = crash::last_end();
        if (!end.empty()) status.reset += " (" + end + ")";
        const std::string trace = ota::install_trace();
        if (!trace.empty()) status.reset += "; " + trace;
      }
      status.memory = crash::memory_line();
      status.internal_free = static_cast<std::uint32_t>(heap_caps_get_free_size(kInternal));
      status.internal_min = static_cast<std::uint32_t>(heap_caps_get_minimum_free_size(kInternal));
      status.internal_largest = static_cast<std::uint32_t>(heap_caps_get_largest_free_block(kInternal));
      status.psram_free = static_cast<std::uint32_t>(heap_caps_get_free_size(kExternal));
      status.stack_free = static_cast<std::uint32_t>(uxTaskGetStackHighWaterMark(nullptr));
      ESP_LOGI(TAG, "internal free %u, least %u, largest %u, server stack left %u", static_cast<unsigned>(status.internal_free), static_cast<unsigned>(status.internal_min),
               static_cast<unsigned>(status.internal_largest), static_cast<unsigned>(status.stack_free));
      return send_json(request, "200 OK", status_json(status));
    }
    case Route::kSolar:
    case Route::kNetwork:
    case Route::kSettings:
    case Route::kAbout:
    case Route::kChecker:
    case Route::kConfig:
    case Route::kThresholds:
    case Route::kBoard:
    case Route::kLog:
    case Route::kDumpInfo:
    case Route::kHistory:
      return send_data(request, route_of(request->uri));
    case Route::kFirmware: {   // the card: signed in and changes from the web on, also to read
      if (signed_in(request).empty()) return send_json(request, status_line(401), error_json("not_signed_in"));
      if (!g_pages.settings().web_edit) return send_json(request, status_line(403), error_json("edit_off"));
      if (!g_pages.firmware) return send_json(request, status_line(404), error_json("not_available"));
      const std::string asked = language_of(request->uri);
      return send_json(request, status_line(200), g_pages.firmware(request->uri, asked.empty() ? std::string_view(g_language) : std::string_view(asked)));
    }
    case Route::kDump:
      if (signed_in(request).empty()) return send_json(request, status_line(401), error_json("not_signed_in"));
      return send_dump(request);
    case Route::kUpdateCard: {   // the card: signed in and changes from the web on, also to read
      if (signed_in(request).empty()) return send_json(request, status_line(401), error_json("not_signed_in"));
      if (!g_pages.settings().web_edit) return send_json(request, status_line(403), error_json("edit_off"));
      if (!g_pages.card_images) return send_json(request, status_line(404), error_json("not_available"));
      std::vector<std::string> paths;
      const std::string error = g_pages.card_images(paths);
      if (!error.empty()) return send_json(request, status_line(409), error_json(error));
      json::Writer w;
      w.begin_object().key("images").begin_array();
      for (const std::string& path : paths) w.string(path);
      w.end_array().end_object();
      return send_json(request, status_line(200), w.str());
    }
    case Route::kSdList:
    case Route::kSdImports:
    case Route::kSdFile: {   // the card: signed in and changes from the web on, also to read
      if (signed_in(request).empty()) return send_json(request, status_line(401), error_json("not_signed_in"));
      if (!g_pages.settings().web_edit) return send_json(request, status_line(403), error_json("edit_off"));
      if (route_of(request->uri) == Route::kSdImports) {   // read once each time a person asks
        if (!g_pages.import_list) return send_json(request, status_line(404), error_json("not_available"));
        std::vector<std::string> folders;
        const std::string error = g_pages.import_list(folders);
        if (!error.empty()) return send_json(request, status_line(409), error_json(error));
        return send_json(request, status_line(200), restore::folders_json(folders));
      }
      if (route_of(request->uri) == Route::kSdFile) return files::download(request, common_headers);
      const files::Answer answer = files::list(request->uri);
      return send_json(request, status_line(answer.status), answer.body);
    }
    default:
      return send_json(request, "404 Not Found", error_json("not_found"));
  }
}

}  // namespace

unsigned tls_internal_blocks() { return g_tls_internal.load(); }

void install_tls_memory() {
  if (mbedtls_platform_set_calloc_free(&tls_calloc, &tls_free) != 0) ESP_LOGE(TAG, "the memory of TLS could not be set");
}

// The handlers of both servers are the same, from the same table (core/web_api.hpp kEndpoints); only the scheme in the user context differs.
void register_endpoints(httpd_handle_t server, const Scheme* scheme) {
  for (const Endpoint& endpoint : kEndpoints) {
    httpd_uri_t uri{};
    uri.uri = endpoint.uri;
    uri.method = endpoint.method == Method::kGet ? HTTP_GET : HTTP_POST;
    uri.handler = endpoint.method == Method::kGet ? on_get : on_post;
    uri.user_ctx = const_cast<Scheme*>(scheme);
    httpd_register_uri_handler(server, &uri);
  }
}

// The plain HTTP server: the same handlers, the same networks, the same two connections. Without it the access is HTTPS only (`web.http off`).
bool start_plain() {
  httpd_config_t plain = HTTPD_DEFAULT_CONFIG();
  plain.stack_size = kPlainStackBytes;
  plain.task_priority = 3;
  plain.task_caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
  plain.server_port = kPlainPort;
  plain.ctrl_port = ESP_HTTPD_DEF_CTRL_PORT + 2;   // the HTTPS server takes +1
  plain.max_open_sockets = kConnections;
  plain.max_uri_handlers = kEndpointCount;
  plain.max_resp_headers = kMaxResponseHeaders;
  plain.backlog_conn = 2;
  plain.lru_purge_enable = true;
  plain.recv_wait_timeout = 10;
  plain.send_wait_timeout = 10;
  plain.uri_match_fn = httpd_uri_match_wildcard;
  if (httpd_start(&g_plain, &plain) != ESP_OK) {
    g_plain = nullptr;
    ESP_LOGE(TAG, "the HTTP server could not be started");
    return false;
  }
  register_endpoints(g_plain, &kSchemeHttp);
  ESP_LOGI(TAG, "web access on port %d (HTTP)", kPlainPort);
  return true;
}

// The HTTPS server. kRunning when it answers, else why not.
State start_secure() {
  std::uint8_t mac[6] = {0};
  esp_read_mac(mac, ESP_MAC_ETH);
  if (!tlscert::load_or_create(certificate_name(mac), g_material)) return State::kNoCertificate;
  httpd_ssl_config_t ssl = HTTPD_SSL_CONFIG_DEFAULT();
  ssl.httpd.stack_size = kStackBytes;
  ssl.httpd.task_priority = 3;   // below the screen and the reading of the server
  ssl.httpd.max_open_sockets = kConnections;
  ssl.httpd.max_uri_handlers = kEndpointCount;   // one for every GET and one for every POST
  ssl.httpd.max_resp_headers = kMaxResponseHeaders;
  ssl.httpd.backlog_conn = 2;
  ssl.httpd.lru_purge_enable = true;
  ssl.httpd.recv_wait_timeout = 10;
  ssl.httpd.send_wait_timeout = 10;
  ssl.httpd.uri_match_fn = httpd_uri_match_wildcard;
  ssl.port_secure = kPort;
  ssl.alpn_protos = kAlpnProtocols;   // HTTP/1.1 only, never h2 (the list has to live as long as the server: it is a constant)
  ssl.servercert = reinterpret_cast<const std::uint8_t*>(g_material.certificate_pem.data());
  ssl.servercert_len = g_material.certificate_pem.size();
  ssl.prvtkey_pem = reinterpret_cast<const std::uint8_t*>(g_material.key_pem.data());
  ssl.prvtkey_len = g_material.key_pem.size();
  if (httpd_ssl_start(&g_server, &ssl) != ESP_OK) {
    g_server = nullptr;
    ESP_LOGE(TAG, "the HTTPS server could not be started");
    return State::kServerFailed;
  }
  register_endpoints(g_server, &kSchemeHttps);
  ESP_LOGI(TAG, "web access on port %d (HTTPS, HTTP/1.1 only), certificate SHA-256 %s", kPort, g_material.sha256.c_str());
  return State::kRunning;
}

void drop_gate() {
  std::lock_guard<std::mutex> guard(g_gate_lock);
  delete g_gate;
  g_gate = nullptr;
}

// HTTP first: it needs much less memory, so a screen that is short of it still answers there. HTTPS only while enough internal memory is left.
void start(const PanelConfig& config, const Sources& sources, bool network) {
  const auto free_now = [] { return static_cast<std::uint32_t>(heap_caps_get_free_size(kInternal)); };
  const std::uint32_t before = free_now();
  const State planned = plan(network, config.web_http, before);
  if (planned == State::kNoNetwork || planned == State::kLowMemory) {
    if (g_state.load() != planned) ESP_LOGW(TAG, "not started (%s): %u bytes of internal memory are free", network ? "low memory" : "no network", static_cast<unsigned>(before));
    g_state.store(planned);
    return;
  }
  g_pages = sources;
  {
    std::lock_guard<std::mutex> guard(g_gate_lock);
    g_gate = new Gate();   // the sessions and the count of wrong passwords exist only while a server does
  }
  const bool plain = config.web_http && start_plain();
  const State secure = free_now() >= kStartFloor ? start_secure() : State::kLowMemory;
  State result = secure;
  if (secure == State::kRunning) result = config.web_http && !plain ? State::kHttpsOnly : State::kRunning;
  else if (plain) result = secure == State::kLowMemory ? State::kHttpOnlyMemory : State::kHttpOnlyFailed;
  if (!serving(result)) drop_gate();
  g_state.store(result);
  ESP_LOGI(TAG, "web access state %d; internal memory %u -> %u bytes", static_cast<int>(result), static_cast<unsigned>(before), static_cast<unsigned>(free_now()));
}

// Stopping a server waits for the request it is answering, so this must not run in a server's task.
void stop() {
  if (g_server != nullptr) httpd_ssl_stop(g_server);
  if (g_plain != nullptr) httpd_stop(g_plain);
  g_server = nullptr;
  g_plain = nullptr;
  drop_gate();
  g_state.store(State::kOff);
}

void service(const PanelConfig& config, const Sources& sources, bool network) {
  const bool up = serving(g_state.load());
  const bool same = g_tried_us >= 0 && config.web_http == g_http_wanted && config.web_sources == g_sources;
  const int since = g_tried_us < 0 ? -1 : static_cast<int>((esp_timer_get_time() - g_tried_us) / 1000000);
  switch (step(config.web_on, up, same, since)) {
    case Step::kStop:
      stop();
      g_tried_us = -1;   // started again, when still wanted, at the next call
      return;
    case Step::kStart:
      g_sources = config.web_sources;
      g_language = config.language;
      g_http_wanted = config.web_http;
      g_tried_us = esp_timer_get_time();
      start(config, sources, network);
      return;
    case Step::kNothing:
      if (!config.web_on) {
        g_state.store(State::kOff);
        g_tried_us = -1;
      }
      return;
  }
}

State state() { return g_state.load(); }

void load_account() {
  const auth::UserStore stored = store::load_web_account();
  std::lock_guard<std::mutex> guard(g_account_lock);
  g_account = stored;
}

std::string account_name() {
  std::lock_guard<std::mutex> guard(g_account_lock);
  return g_account.empty() ? std::string() : g_account.users().front().name;
}

bool set_account(const std::string& name, const std::string& password) {
  auth::UserStore made;
  if (!web::set_account(made, name, password, random_hex(16), auth::Hasher(hash_password)) || !store::save_web_account(made)) return false;
  std::lock_guard<std::mutex> guard(g_account_lock);
  g_account = made;
  g_end_sessions.store(true);
  return true;
}

bool forget_account() {
  std::lock_guard<std::mutex> guard(g_account_lock);
  g_account.clear();
  g_end_sessions.store(true);
  return store::save_web_account(g_account);
}

bool running() { return serving(g_state.load()); }

std::string fingerprint() { return https_up(g_state.load()) ? g_material.sha256 : std::string(); }

}  // namespace armor::solarhmi::web
