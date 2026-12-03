// ARMOR-NODE-SOLAR-HMI - the web access of the screen: what the paths are, what the answers say and when there is memory enough to serve. No hardware: main/web_panel.cpp applies it.
// The access is off until it is switched on at the screen or on the serial console. It is served over HTTPS (a certificate the screen makes for itself) and, while `web.http` is on, also over plain
// HTTP with the very same paths, pages and rules; only for the networks of the house or the ones listed (core/admin_sources.hpp).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "json.hpp"

namespace armor::solarhmi::web {

constexpr int kPort = 443;                            // HTTPS
constexpr int kPlainPort = 80;                        // HTTP, while `web.http` is on
constexpr std::uint32_t kPlainStackBytes = 12288;     // the stack of the plain server's task: no TLS handshake, but the same handlers (a password check)
constexpr int kMaxResponseHeaders = 10;               // headers a handler may add: the security ones, the cookie and `Connection: close`
constexpr int kConnections = 2;                       // browsers served at once; the one idle the longest gives its place to a new one
constexpr std::uint32_t kStackBytes = 18432;          // the stack of the server's task (a TLS handshake and a password check need most of it)
constexpr std::uint32_t kStartFloor = 64u * 1024u;    // free internal memory without which the server is not started
constexpr std::uint32_t kServeFloor = 8u * 1024u;     // largest free internal block under which a request is answered "busy"

inline bool may_start(std::uint32_t internal_free) { return internal_free >= kStartFloor; }
inline bool may_serve(std::uint32_t internal_largest) { return internal_largest >= kServeFloor; }

// How a browser reaches the pages. Everything the server answers is decided by the path and the method, never by the scheme: the two servers register the same table (kEndpoints) with the
// same handlers. The only differences a scheme makes are the `Secure` attribute of the cookie (a browser drops it over plain HTTP) and the certificate.
enum class Scheme { kHttps, kHttp };
enum class Method { kGet, kPost };
struct Endpoint {
  Method method;
  const char* uri;
};
constexpr Endpoint kEndpoints[] = {{Method::kGet, "/*"}, {Method::kPost, "/*"}};   // one for every GET and one for every POST (the handlers sort the paths out)
constexpr int kEndpointCount = static_cast<int>(sizeof(kEndpoints) / sizeof(kEndpoints[0]));

// The application protocols offered in the TLS handshake: HTTP/1.1 only. The server cannot speak HTTP/2, so "h2" must never be on the list (a browser that was told "h2" would send frames the server
// cannot read and show a blank page). The list ends with a null pointer, as esp_https_server wants it.
inline const char* kAlpnProtocols[] = {"http/1.1", nullptr};   // not const: httpd_ssl_config_t takes a `const char**`
inline bool alpn_is_http11_only() {
  int count = 0;
  for (const char* const* p = kAlpnProtocols; *p != nullptr; ++p, ++count) {
    if (std::string_view(*p) != "http/1.1") return false;
  }
  return count == 1;
}

enum class Route { kSession, kStatus, kLogin, kLogout, kSolar, kNetwork, kSettings, kAbout, kChecker, kNotFound };

// The route of a request; what follows "?" is not part of the path.
inline Route route_of(std::string_view uri) {
  const std::string_view path = uri.substr(0, uri.find('?'));
  if (path == "/api/v1/session") return Route::kSession;
  if (path == "/api/v1/status") return Route::kStatus;
  if (path == "/api/v1/login") return Route::kLogin;
  if (path == "/api/v1/logout") return Route::kLogout;
  if (path == "/api/v1/solar") return Route::kSolar;
  if (path == "/api/v1/network") return Route::kNetwork;
  if (path == "/api/v1/settings") return Route::kSettings;
  if (path == "/api/v1/about") return Route::kAbout;
  if (path == "/api/v1/checker") return Route::kChecker;
  return Route::kNotFound;
}

// The files of the pages: 0 the page, 1 its program, 2 its words, 3 its look; -1: not a file of the panel.
inline int asset_of(std::string_view uri) {
  const std::string_view path = uri.substr(0, uri.find('?'));
  if (path == "/" || path == "/index.html") return 0;
  if (path == "/app.js") return 1;
  if (path == "/text.js") return 2;
  if (path == "/style.css") return 3;
  return -1;
}

inline std::string error_json(std::string_view code) {
  json::Writer w;
  w.begin_object().field("error", code).end_object();
  return w.str();
}

// The last report of the checker of batteries and inverters, of each kind, for somebody signed in: the text as the screen wrote it and the report as JSON (put in as it is when it is a
// document, left out when it is not). "" for a kind that has no report. Read only: the web access cannot start a check.
inline std::string checker_json(std::string_view battery_text, std::string_view battery_report, std::string_view inverter_text, std::string_view inverter_report) {
  json::Writer w;
  const auto kind = [&w](const char* name, std::string_view text, std::string_view report) {
    w.key(name).begin_object().field("text", text);
    json::Value parsed;
    if (!report.empty() && json::parse(report, parsed) && parsed.is_object()) w.key("report").raw(report);
    w.end_object();
  };
  w.begin_object();
  kind("battery", battery_text, battery_report);
  kind("inverter", inverter_text, inverter_report);
  w.end_object();
  return w.str();
}

// `user` is "" for a browser that has not signed in; `has_account` is false until an account is written at the screen or on the console.
inline std::string session_json(std::string_view version, std::string_view language, std::string_view user, bool has_account) {
  json::Writer w;
  w.begin_object().field("ecosystem", "A.R.M.O.R.").field("project", "ARMOR-NODE-SOLAR-HMI").field("kind", "solar-hmi").field("version", version).field("language", language)
      .field("setup", !has_account).field("authenticated", !user.empty()).field("user", user).end_object();
  return w.str();
}

// What the status says, to somebody signed in. No secret.
struct Status {
  std::string version;
  long long uptime_s = 0;
  std::string link;                 // what the reading of the server last came to
  std::uint32_t internal_free = 0, internal_min = 0, internal_largest = 0, psram_free = 0;
  std::uint32_t stack_free = 0;     // the least that has been left of the server's task stack
};

inline std::string status_json(const Status& s) {
  json::Writer w;
  w.begin_object().field("version", s.version).field("uptime_s", s.uptime_s).field("link", s.link);
  w.key("memory").begin_object().field("internal_free", static_cast<long long>(s.internal_free)).field("internal_min", static_cast<long long>(s.internal_min))
      .field("internal_largest", static_cast<long long>(s.internal_largest)).field("psram_free", static_cast<long long>(s.psram_free)).field("web_stack_free", static_cast<long long>(s.stack_free))
      .end_object();
  w.end_object();
  return w.str();
}

// The name in the certificate, from the MAC address of the board.
inline std::string certificate_name(const std::uint8_t* mac) {
  static const char digits[] = "0123456789abcdef";
  std::string out = "armor-solar-hmi-";
  for (int i = 3; i < 6; ++i) {
    out += digits[mac[i] >> 4];
    out += digits[mac[i] & 15];
  }
  return out;
}

// One half (0 or 1) of the SHA-256 fingerprint as a browser writes it: sixteen pairs of capital digits with colons. "" when the text is not a fingerprint.
inline std::string fingerprint_line(std::string_view hex, int half) {
  if (hex.size() != 64 || half < 0 || half > 1) return "";
  std::string out;
  for (std::size_t i = 0; i < 32; ++i) {
    const char c = hex[static_cast<std::size_t>(half) * 32 + i];
    if (i != 0 && i % 2 == 0) out += ':';
    out += c >= 'a' && c <= 'f' ? static_cast<char>(c - 'a' + 'A') : c;
  }
  return out;
}

}  // namespace armor::solarhmi::web
