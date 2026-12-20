// ARMOR-NODE-SOLAR-HMI - signing in to the web access: one account, written at the screen or on the serial console (never over the web, and there is no account to start with), sessions
// that end when idle, and a growing wait after wrong passwords. The rules are those of the field nodes (core/auth.hpp). No hardware: the password hash and the random token are given.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstdint>
#include <string>
#include <string_view>

#include "auth.hpp"
#include "json.hpp"

namespace armor::solarhmi::web {

constexpr const char* kCookie = "armor_session_tls";
// the session of a plain HTTP sign-in has a name of its own: a browser does not let an address that is not HTTPS replace a `Secure` cookie of the same name, so a cookie
// left from an HTTPS sign-in would hide it and the page would fall back to the sign-in without a word
constexpr const char* kCookiePlain = "armor_session_http";
inline const char* cookie_name(bool secure) { return secure ? kCookie : kCookiePlain; }
constexpr int kCookieSeconds = 30 * 60;
constexpr std::size_t kMaxBody = 512;   // of a sign-in (core/web_api.hpp kMaxEditBody: of a change)

// Writes the one account, replacing whatever was there. False (and nothing changed) when the name or the password cannot be used.
inline bool set_account(auth::UserStore& users, std::string_view name, std::string_view password, std::string_view salt, const auth::Hasher& hasher) {
  auth::UserStore made;
  if (made.add(name, password, auth::Role::kAdmin, salt, hasher) != auth::Result::kOk) return false;
  users = made;
  return true;
}
inline std::string account_name(const auth::UserStore& users) { return users.empty() ? std::string() : users.users().front().name; }

// The session token of a "Cookie" header, or "".
inline std::string token_of(std::string_view cookies, bool secure = true) {
  const std::string key = std::string(cookie_name(secure)) + "=";
  std::size_t at = 0;
  while (at < cookies.size()) {
    while (at < cookies.size() && (cookies[at] == ' ' || cookies[at] == ';')) ++at;
    const std::size_t end = cookies.find(';', at);
    const std::string_view one = cookies.substr(at, end == std::string_view::npos ? std::string_view::npos : end - at);
    if (one.substr(0, key.size()) == key) return std::string(one.substr(key.size()));
    if (end == std::string_view::npos) break;
    at = end;
  }
  return "";
}

// `secure` is false only for a request that came over plain HTTP: a browser does not keep a `Secure` cookie from an address that is not HTTPS, so nobody could sign in.
inline std::string cookie_value(std::string_view token, int max_age, bool secure = true) {
  return std::string(cookie_name(secure)) + "=" + std::string(token) + "; Path=/; HttpOnly; SameSite=Strict;" + (secure ? " Secure;" : "") + " Max-Age=" + std::to_string(max_age);
}

struct LoginAnswer {
  int status = 500;        // 200, 400, 401, 403 or 429
  std::string error;       // "" when signed in
  std::string token;       // the new session, when status is 200
  unsigned wait_s = 0;
};

class Gate {
 public:
  // `body` is {"user":"..","password":".."}; `fresh` is a new random token of at least 32 characters.
  LoginAnswer login(const auth::UserStore& users, std::uint32_t source, std::string_view body, std::string fresh, std::uint64_t now_ms, const auth::Hasher& hasher) {
    if (users.empty()) return {403, "setup_required", "", 0};
    json::Value document;
    if (body.size() > kMaxBody || !json::parse(body, document) || !document.is_object()) return {400, "invalid", "", 0};
    const std::string user = document.string_or("user", ""), password = document.string_or("password", "");
    const std::uint32_t person = auth::user_key(user);
    if (!by_address_.allowed(source, now_ms)) return {429, "too_many_attempts", "", by_address_.wait_s(source, now_ms)};
    if (!by_person_.allowed(person, now_ms)) return {429, "too_many_attempts", "", by_person_.wait_s(person, now_ms)};
    if (!by_address_.minute_allowed(now_ms)) return {429, "too_many_attempts", "", by_address_.minute_wait_s(now_ms)};
    auth::Role role = auth::Role::kViewer;
    if (password.size() > auth::kMaxPassword || !users.verify(user, password, hasher, role)) {
      by_address_.failure(source, now_ms);
      by_address_.minute_failure(now_ms);
      by_person_.failure(person, now_ms);
      return {401, "wrong_credentials", "", 0};
    }
    by_address_.success(source);
    by_person_.success(person);
    if (fresh.size() < 32) return {500, "no_random", "", 0};
    sessions_.create(fresh, user, role, now_ms);
    return {200, "", fresh, 0};
  }
  // The name behind a session, refreshed; "" when there is none.
  std::string who(std::string_view token, std::uint64_t now_ms) {
    const auth::Session* session = sessions_.touch(token, now_ms);
    return session == nullptr ? std::string() : session->user;
  }
  void logout(std::string_view token) { sessions_.end(token); }
  void end_all() { sessions_.clear(); }   // after the account changed

 private:
  auth::SessionTable sessions_;
  auth::LoginThrottle by_address_, by_person_;
};

inline std::string wait_json(const LoginAnswer& answer) {
  json::Writer w;
  w.begin_object().field("error", answer.error);
  if (answer.wait_s != 0) w.field("wait_s", static_cast<int>(answer.wait_s));
  w.end_object();
  return w.str();
}

}  // namespace armor::solarhmi::web
