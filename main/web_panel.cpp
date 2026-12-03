// ARMOR-NODE-SOLAR-HMI - the HTTPS server of the web access and, while `web.http` is on, the plain HTTP one with the very same handlers (see web_panel.hpp). Two connections at most on each, for the
// allowed networks only; the buffers of TLS live in the external memory.
// NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include "web_panel.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include <atomic>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <utility>

#include "admin_sources.hpp"
#include "body_guard.hpp"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_https_server.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "link.hpp"
#include "mbedtls/md.h"
#include "mbedtls/pkcs5.h"
#include "mbedtls/platform.h"
#include "store.hpp"
#include "tester_store.hpp"
#include "tls_cert.hpp"
#include "web_api.hpp"
#include "web_auth.hpp"
#include "web_data.hpp"

// The files of the pages, inside the image (main/CMakeLists.txt); each ends in a NUL that is not sent.
extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[] asm("_binary_index_html_end");
extern const char app_js_start[] asm("_binary_app_js_start");
extern const char app_js_end[] asm("_binary_app_js_end");
extern const char text_js_start[] asm("_binary_text_js_start");
extern const char text_js_end[] asm("_binary_text_js_end");
extern const char style_css_start[] asm("_binary_style_css_start");
extern const char style_css_end[] asm("_binary_style_css_end");

namespace armor::solarhmi::web {
namespace {

constexpr const char* TAG = "solar-web";
constexpr std::uint32_t kInternal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
constexpr std::uint32_t kExternal = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;

std::atomic<unsigned> g_tls_internal{0};   // TLS blocks that the external memory could not give
std::string g_sources, g_language;    // of the settings; written once, before the server starts (no password is kept here)
tlscert::Material g_material;         // written once, before g_running
httpd_handle_t g_server = nullptr;         // HTTPS
httpd_handle_t g_plain = nullptr;          // HTTP, only while `web.http` is on
const Scheme kSchemeHttps = Scheme::kHttps;   // what the user context of a registration points to
const Scheme kSchemeHttp = Scheme::kHttp;
std::atomic<bool> g_running{false};
std::mutex g_account_lock;
auth::UserStore g_account;                  // under g_account_lock
std::atomic<bool> g_end_sessions{false};    // the account changed: the server's task ends the sessions before it answers again
Sources g_pages;                            // written once, before the server starts
Gate* g_gate = nullptr;                     // made when the server starts; used by the server's task only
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
  if (g_end_sessions.exchange(false)) g_gate->end_all();
  return g_gate->who(token_of(header_of(request, "Cookie")), now_ms());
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
    case 413: return "413 Payload Too Large";
    case 429: return "429 Too Many Requests";
    default: return "500 Internal Server Error";
  }
}

esp_err_t post_answer(httpd_req_t* request) {
  esp_err_t answered = ESP_OK;
  if (!admitted(request, answered)) return answered;
  // a page of another site cannot add this header, so it cannot sign anybody in or out
  if (header_of(request, "X-Requested-With") != "armor") return send_json(request, status_line(403), error_json("forbidden"));
  const Route route = route_of(request->uri);
  if (route == Route::kLogout) {
    g_gate->logout(token_of(header_of(request, "Cookie")));
    const std::string expired = cookie_value("", 0, secure_of(request));
    httpd_resp_set_hdr(request, "Set-Cookie", expired.c_str());
    return send_json(request, status_line(200), "{\"ok\":true}");
  }
  if (route != Route::kLogin) return send_json(request, "404 Not Found", error_json("not_found"));
  if (request->content_len == 0 || request->content_len > kMaxBody) return send_json(request, status_line(413), error_json("too_large"));
  std::string body(request->content_len, '\0');
  std::size_t got = 0;
  // core/body_guard.hpp: fifteen seconds without a byte and a total of 20 s plus 1 s per KB, so a browser that sends a byte now and then does not hold the one thread of the server
  armor::bodyguard::BodyClock pace(esp_timer_get_time(), armor::bodyguard::json_total_us(body.size()));
  while (got < body.size()) {
    if (pace.over(esp_timer_get_time())) return ESP_FAIL;
    const int n = httpd_req_recv(request, body.data() + got, body.size() - got);
    if (n == HTTPD_SOCK_ERR_TIMEOUT) { if (pace.stalled(esp_timer_get_time())) return ESP_FAIL; continue; }
    if (n <= 0) return ESP_FAIL;   // a browser that stops sending loses the connection
    pace.got_data(esp_timer_get_time());
    got += static_cast<std::size_t>(n);
  }
  if (g_end_sessions.exchange(false)) g_gate->end_all();
  const LoginAnswer answer = g_gate->login(account_copy(), source_of(request), body, random_hex(32), now_ms(), hash_password);
  ESP_LOGI(TAG, "sign-in %s, server stack left %u", answer.status == 200 ? "accepted" : "refused", static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
  if (answer.status != 200) return send_json(request, status_line(answer.status), wait_json(answer));
  const std::string cookie = cookie_value(answer.token, kCookieSeconds, secure_of(request));
  httpd_resp_set_hdr(request, "Set-Cookie", cookie.c_str());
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
  return httpd_resp_send(request, file.begin, static_cast<ssize_t>(file.end - file.begin - 1));
}

// The answer of a page, for somebody signed in.
esp_err_t send_data(httpd_req_t* request, Route route) {
  if (signed_in(request).empty()) return send_json(request, status_line(401), error_json("not_signed_in"));
  std::string body;
  if (route == Route::kSolar) {
    const net::View view = net::view();
    body = solar_json(view.snapshot, view.link);
  } else if (route == Route::kNetwork) {
    body = network_json(g_pages.settings(), g_pages.facts());
  } else if (route == Route::kSettings) {
    body = settings_json(g_pages.settings(), g_pages.facts());
  } else if (route == Route::kChecker) {
    namespace checker = tester::store;
    body = checker_json(checker::load_report_text("battery"), checker::load_report_json("battery"), checker::load_report_text("inverter"), checker::load_report_json("inverter"));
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
      return send_json(request, "200 OK", session_json(version, g_language, signed_in(request), !account_copy().empty()));
    case Route::kStatus: {
      if (signed_in(request).empty()) return send_json(request, status_line(401), error_json("not_signed_in"));
      Status status;
      status.version = version;
      status.uptime_s = esp_timer_get_time() / 1000000;
      status.link = net::last_result();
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
      return send_data(request, route_of(request->uri));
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
void start_plain() {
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
    ESP_LOGE(TAG, "the HTTP server could not be started: the access stays HTTPS only");
    return;
  }
  register_endpoints(g_plain, &kSchemeHttp);
  ESP_LOGI(TAG, "web access also on port %d (HTTP, the same pages)", kPlainPort);
}

bool start(const PanelConfig& config, Sources sources) {
  if (!config.web_on || g_running.load()) return g_running.load();
  const std::size_t before = heap_caps_get_free_size(kInternal);
  if (!may_start(static_cast<std::uint32_t>(before))) {
    ESP_LOGW(TAG, "not started: only %u bytes of internal memory are free", static_cast<unsigned>(before));
    return false;
  }
  g_sources = config.web_sources;
  g_language = config.language;
  g_pages = std::move(sources);
  std::uint8_t mac[6] = {0};
  esp_read_mac(mac, ESP_MAC_ETH);
  if (!tlscert::load_or_create(certificate_name(mac), g_material)) return false;   // without a certificate there is no HTTPS server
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
  g_gate = new Gate();   // the sessions and the count of wrong passwords exist only while the server does
  if (httpd_ssl_start(&g_server, &ssl) != ESP_OK) {
    g_server = nullptr;
    delete g_gate;
    g_gate = nullptr;
    ESP_LOGE(TAG, "the HTTPS server could not be started");
    return false;
  }
  register_endpoints(g_server, &kSchemeHttps);
  if (config.web_http) start_plain();
  g_running.store(true);
  const std::size_t after = heap_caps_get_free_size(kInternal);
  ESP_LOGI(TAG, "web access on port %d (HTTPS, HTTP/1.1 only), certificate SHA-256 %s; internal memory %u -> %u bytes", kPort, g_material.sha256.c_str(), static_cast<unsigned>(before),
           static_cast<unsigned>(after));
  return true;
}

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

bool running() { return g_running.load(); }

std::string fingerprint() { return g_running.load() ? g_material.sha256 : std::string(); }

}  // namespace armor::solarhmi::web
