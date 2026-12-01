// ARMOR-NODE-SOLAR-HMI - the HTTPS server of the web access (see web_panel.hpp). Two connections at most, for the allowed networks only; the buffers of TLS live in the external memory.
// NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include "web_panel.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include <atomic>
#include <cstdint>
#include <cstring>

#include "admin_sources.hpp"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_https_server.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "link.hpp"
#include "mbedtls/platform.h"
#include "tls_cert.hpp"
#include "web_api.hpp"

namespace armor::solarhmi::web {
namespace {

constexpr const char* TAG = "solar-web";
constexpr std::uint32_t kInternal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
constexpr std::uint32_t kExternal = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;

bool g_tls_external = false;          // set once at the start, before any other task exists
std::string g_sources, g_language;    // of the settings; written once, before the server starts (no password is kept here)
tlscert::Material g_material;         // written once, before g_running
httpd_handle_t g_server = nullptr;
std::atomic<bool> g_running{false};

void* tls_calloc(std::size_t count, std::size_t size) {
  if (g_tls_external) {
    void* memory = heap_caps_calloc(count, size, kExternal);
    if (memory != nullptr) return memory;
  }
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
  httpd_resp_set_hdr(request, "X-Content-Type-Options", "nosniff");
  httpd_resp_set_hdr(request, "X-Frame-Options", "DENY");
  httpd_resp_set_hdr(request, "Referrer-Policy", "no-referrer");
  httpd_resp_set_hdr(request, "Content-Security-Policy", "default-src 'self'; frame-ancestors 'none'");
  httpd_resp_set_status(request, status);
  httpd_resp_set_type(request, "application/json");
  return httpd_resp_send(request, body.c_str(), static_cast<ssize_t>(body.size()));
}

esp_err_t on_get(httpd_req_t* request) {
  if (!adminsrc::allowed(source_of(request), g_sources)) return send_json(request, "403 Forbidden", error_json("outside_network"));
  if (!may_serve(static_cast<std::uint32_t>(heap_caps_get_largest_free_block(kInternal)))) return send_json(request, "503 Service Unavailable", error_json("busy"));
  const std::string version = esp_app_get_description()->version;
  switch (route_of(request->uri)) {
    case Route::kSession:
      return send_json(request, "200 OK", session_json(version, g_language));
    case Route::kStatus: {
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
    default:
      return send_json(request, "404 Not Found", error_json("not_found"));
  }
}

}  // namespace

void install_tls_memory(bool access_on) {
  g_tls_external = access_on;
  if (mbedtls_platform_set_calloc_free(&tls_calloc, &tls_free) != 0) ESP_LOGE(TAG, "the memory of TLS could not be set");
}

bool start(const PanelConfig& config) {
  if (!config.web_on || g_running.load()) return g_running.load();
  const std::size_t before = heap_caps_get_free_size(kInternal);
  if (!may_start(static_cast<std::uint32_t>(before))) {
    ESP_LOGW(TAG, "not started: only %u bytes of internal memory are free", static_cast<unsigned>(before));
    return false;
  }
  g_sources = config.web_sources;
  g_language = config.language;
  std::uint8_t mac[6] = {0};
  esp_read_mac(mac, ESP_MAC_ETH);
  if (!tlscert::load_or_create(certificate_name(mac), g_material)) return false;   // without a certificate there is no server: never plain HTTP
  httpd_ssl_config_t ssl = HTTPD_SSL_CONFIG_DEFAULT();
  ssl.httpd.stack_size = kStackBytes;
  ssl.httpd.task_priority = 3;   // below the screen and the reading of the server
  ssl.httpd.max_open_sockets = kConnections;
  ssl.httpd.max_uri_handlers = 4;
  ssl.httpd.backlog_conn = 2;
  ssl.httpd.lru_purge_enable = true;
  ssl.httpd.recv_wait_timeout = 10;
  ssl.httpd.send_wait_timeout = 10;
  ssl.httpd.uri_match_fn = httpd_uri_match_wildcard;
  ssl.port_secure = kPort;
  ssl.servercert = reinterpret_cast<const std::uint8_t*>(g_material.certificate_pem.data());
  ssl.servercert_len = g_material.certificate_pem.size();
  ssl.prvtkey_pem = reinterpret_cast<const std::uint8_t*>(g_material.key_pem.data());
  ssl.prvtkey_len = g_material.key_pem.size();
  if (httpd_ssl_start(&g_server, &ssl) != ESP_OK) {
    g_server = nullptr;
    ESP_LOGE(TAG, "the HTTPS server could not be started");
    return false;
  }
  httpd_uri_t get{};
  get.uri = "/*";
  get.method = HTTP_GET;
  get.handler = on_get;
  httpd_register_uri_handler(g_server, &get);
  g_running.store(true);
  const std::size_t after = heap_caps_get_free_size(kInternal);
  ESP_LOGI(TAG, "web access on port %d (HTTPS), certificate SHA-256 %s; internal memory %u -> %u bytes", kPort, g_material.sha256.c_str(), static_cast<unsigned>(before),
           static_cast<unsigned>(after));
  return true;
}

bool running() { return g_running.load(); }

std::string fingerprint() { return g_running.load() ? g_material.sha256 : std::string(); }

}  // namespace armor::solarhmi::web
