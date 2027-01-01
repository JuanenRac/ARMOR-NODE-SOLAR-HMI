// ARMOR-NODE-SOLAR-HMI - the settings of the screen saved as a file (for the microSD card) and read back. The plain settings are those a browser may change (core/web_config.hpp); the
// passwords go in only when a passphrase is typed, and then only encrypted: PBKDF2-HMAC-SHA256 with a random salt, ChaCha20-Poly1305 (core/secret_seal.hpp) with a random nonce, and the
// header and the plain settings authenticated with them. The passphrase is never kept or written. What a file would change is applied as a whole or not at all; a setting an older or newer version wrote and this one does not know or take is left out and named, never a reason to refuse the file. The PIN, the web account, the certificate,
// the switch of the battery orders, `web.edit` and the demonstration mode are never in the file. No hardware: tested on a computer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "hmac_sha256.hpp"
#include "json.hpp"
#include "panel_config.hpp"
#include "panel_console.hpp"
#include "pin_gate.hpp"
#include "secret_seal.hpp"
#include "web_config.hpp"

namespace armor::solarhmi::backup {

constexpr const char* kFormat = "armor-solar-hmi-settings";
constexpr std::size_t kMinPassphrase = 10, kMaxPassphrase = 128;
constexpr std::uint32_t kDefaultIterations = 100000, kLeastIterations = 10000, kMostIterations = 500000;
constexpr std::size_t kSaltBytes = 16;
constexpr std::size_t kMaxFile = 16 * 1024;

inline bool passphrase_usable(std::string_view passphrase) { return passphrase.size() >= kMinPassphrase && passphrase.size() <= kMaxPassphrase; }

// PBKDF2-HMAC-SHA256 of a passphrase, one block. The software one of core/pin_gate.hpp by default; a board may give one with its hardware SHA (the same result, sooner).
using Derive = hash::Digest (*)(std::string_view passphrase, const std::uint8_t* salt, std::size_t salt_size, std::uint32_t iterations);

namespace detail {

inline std::string bytes_text(const std::uint8_t* data, std::size_t size) { return std::string(reinterpret_cast<const char*>(data), size); }

inline seal::Key key_of(std::string_view passphrase, const std::string& salt, std::uint32_t iterations, Derive derive = &pbkdf2_block) {
  const hash::Digest digest = derive(passphrase, reinterpret_cast<const std::uint8_t*>(salt.data()), salt.size(), iterations);
  seal::Key key{};
  for (std::size_t i = 0; i < key.size(); ++i) key[i] = digest[i];
  return key;
}

// What is authenticated with the secrets: the header and every plain setting of the file, in the order of the file. A file is written in the order of the table of its
// version (kPlainKeys), so this is the text that version sealed, also when a later version knows more settings or fewer.
inline std::string bound_text(std::uint32_t iterations, const std::string& salt_hex, const json::Value& values) {
  std::string out = std::string(kFormat) + ":1:" + std::to_string(iterations) + ":" + salt_hex + "\n";
  for (std::size_t i = 0; i < values.names.size(); ++i) {
    const json::Value& value = values.items[i];
    if (value.is_string()) out += values.names[i] + "=" + std::to_string(value.text.size()) + ":" + value.text + "\n";
  }
  return out;
}

inline std::string values_json(const PanelConfig& config) {
  json::Writer w;
  w.begin_object();
  for (const char* key : web::kPlainKeys) w.field(key, screen_value(config, key));
  w.end_object();
  return w.str();
}

}  // namespace detail

// Whether an export may be made with this passphrase: "" when it may. An empty passphrase is the usual export, without any password, and is always allowed. With one, the switch of
// the screen (`sd.passwords`, off by default) has to be on, a browser has to be on HTTPS (`secure`; the screen itself always is) and the passphrase has to be long enough.
inline std::string export_refusal(const PanelConfig& config, std::string_view passphrase, bool secure) {
  if (passphrase.empty()) return "";
  if (!config.export_passwords) return "secrets_off";
  if (!secure) return "https_only";
  return passphrase_usable(passphrase) ? "" : "short_passphrase";
}

// The text of the file. Without a passphrase (empty) it holds no secret. "" when the passphrase is too short or too long. `salt` and `nonce` must be new random bytes each time.
inline std::string save(const PanelConfig& config, std::string_view passphrase, const std::uint8_t (&salt)[kSaltBytes], const std::uint8_t (&nonce)[seal::kNonceBytes],
                        std::uint32_t iterations = kDefaultIterations, Derive derive = &pbkdf2_block) {
  if (!passphrase.empty() && (!passphrase_usable(passphrase) || iterations < kLeastIterations || iterations > kMostIterations)) return "";
  const std::string values = detail::values_json(config);
  std::string out = std::string("{\"format\":\"") + kFormat + "\",\"version\":1,\"values\":" + values;
  if (!passphrase.empty()) {
    json::Value parsed;
    if (!json::parse(values, parsed)) return "";
    json::Writer secrets;
    secrets.begin_object();
    for (const char* key : web::kSecretKeys) secrets.field(key, web::secret_of(config, key));
    secrets.end_object();
    const std::string salt_bytes = detail::bytes_text(salt, kSaltBytes);
    const std::string salt_hex = hash::to_hex(salt, kSaltBytes);
    const seal::Key key = detail::key_of(passphrase, salt_bytes, iterations, derive);
    const std::string sealed = seal::encrypt(key, nonce, detail::bound_text(iterations, salt_hex, parsed), secrets.str());
    out += ",\"secrets\":{\"kdf\":\"pbkdf2-sha256\",\"cipher\":\"chacha20-poly1305\",\"iterations\":" + std::to_string(iterations) + ",\"salt\":\"" + salt_hex + "\",\"nonce\":\"" +
           hash::to_hex(nonce, seal::kNonceBytes) + "\",\"data\":\"" + hash::to_hex(reinterpret_cast<const std::uint8_t*>(sealed.data()), sealed.size()) + "\"}";
  }
  return out + "}";
}

struct Loaded {
  std::string error;      // "" when the file can be applied; "invalid", "needs_passphrase" or "wrong_passphrase" (also a changed file)
  std::string key;        // not used any more: a setting that is not taken is named in `unknown` or `refused`
  bool has_secrets = false;
  PanelConfig next;       // the settings as they would be; only meaningful without an error
  std::vector<std::string> changed;            // the plain settings that would change
  std::vector<std::string> secrets_replaced;   // the NAMES of the passwords that would change, never their values
  // What is not taken, so that a file of an older or a newer version is still read: settings this screen does not know (or that never travel, such as web.edit), values
  // it refuses (they keep the value of now), and the settings of this screen the file does not have (they keep the value of now too).
  std::vector<std::string> unknown, refused, missing;
};

// Reads a file against the settings of now. Nothing is applied here: the caller shows `changed` and `secrets_replaced`, asks, and then keeps `next`. A file without secrets keeps the
// passwords the screen holds. `derive` turns the passphrase into the key (see Derive). A setting the screen does not know or does not take is left out and named in `unknown` or
// `refused`, never a reason to refuse the file; only a file that is not of this kind or whose passwords do not open is refused as a whole.
inline Loaded load(const PanelConfig& current, std::string_view text, std::string_view passphrase, Derive derive = &pbkdf2_block) {
  Loaded out;
  out.next = current;
  const auto fail = [&out, &current](const char* why, const std::string& key = std::string()) {
    out.error = why;
    out.key = key;
    out.next = current;
    out.changed.clear();
    out.secrets_replaced.clear();
    out.unknown.clear();
    out.refused.clear();
    out.missing.clear();
    return out;
  };
  json::Value document;
  if (text.size() > kMaxFile || !json::parse(text, document) || !document.is_object() || document.string_or("format", "") != kFormat || document.integer_or("version", 0, 0, 1000) != 1) return fail("invalid");
  const json::Value* values = document.get("values");
  if (values == nullptr || !values->is_object()) return fail("invalid");

  std::string opened;
  if (const json::Value* secrets = document.get("secrets"); secrets != nullptr) {
    out.has_secrets = true;
    if (!secrets->is_object() || secrets->string_or("kdf", "") != "pbkdf2-sha256" || secrets->string_or("cipher", "") != "chacha20-poly1305") return fail("invalid");
    const auto iterations = static_cast<std::uint32_t>(secrets->integer_or("iterations", 0, 0, kMostIterations));
    const std::string salt_hex = secrets->string_or("salt", "");
    std::string salt, nonce, sealed;
    if (iterations < kLeastIterations || !hash::from_hex(salt_hex, salt) || salt.size() != kSaltBytes || !hash::from_hex(secrets->string_or("nonce", ""), nonce) || nonce.size() != seal::kNonceBytes ||
        !hash::from_hex(secrets->string_or("data", ""), sealed))
      return fail("invalid");
    if (passphrase.empty()) return fail("needs_passphrase");
    if (!passphrase_usable(passphrase)) return fail("wrong_passphrase");
    const seal::Key key = detail::key_of(passphrase, salt, iterations, derive);
    if (!seal::decrypt(key, reinterpret_cast<const std::uint8_t*>(nonce.data()), detail::bound_text(iterations, salt_hex, *values), sealed, opened)) return fail("wrong_passphrase");
  }

  // a value is tried on a copy, so that one that is refused leaves nothing behind
  const auto take = [&out](const std::string& name, const std::string& text) {
    PanelConfig trial = out.next;
    if (!screen_set(trial, name, text)) return false;
    out.next = std::move(trial);
    return true;
  };
  std::vector<std::size_t> waiting;   // refused once: two limits checked against each other may only be taken in one order
  for (std::size_t i = 0; i < values->names.size(); ++i) {
    const std::string& name = values->names[i];
    const json::Value& value = values->items[i];
    if (!web::plain_key(name) || !value.is_string()) {
      out.unknown.push_back(name);
      continue;
    }
    if (screen_value(out.next, name) == value.text) continue;
    if (!take(name, value.text)) {
      waiting.push_back(i);
      continue;
    }
    out.changed.push_back(name);
  }
  for (bool moved = true; moved;) {
    moved = false;
    for (std::size_t w = 0; w < waiting.size();) {
      const std::string& name = values->names[waiting[w]];
      if (!take(name, values->items[waiting[w]].text)) {
        ++w;
        continue;
      }
      out.changed.push_back(name);
      waiting.erase(waiting.begin() + static_cast<std::ptrdiff_t>(w));
      moved = true;
    }
  }
  for (const std::size_t i : waiting) out.refused.push_back(values->names[i]);
  for (const char* key : web::kPlainKeys)
    if (values->get(key) == nullptr) out.missing.emplace_back(key);
  if (out.has_secrets) {
    json::Value secrets;
    if (!json::parse(opened, secrets) || !secrets.is_object()) return fail("invalid");
    for (std::size_t i = 0; i < secrets.names.size(); ++i) {
      const std::string& name = secrets.names[i];
      const json::Value& value = secrets.items[i];
      if (!web::secret_key(name) || !value.is_string()) {
        out.unknown.push_back(name);
        continue;
      }
      if (web::secret_of(out.next, name) == value.text) continue;
      if (!take(name, value.text)) {
        out.refused.push_back(name);
        continue;
      }
      out.secrets_replaced.push_back(name);
    }
  }
  // a public destination that moved lost its password (core/panel_console.hpp): it is named among the passwords that change
  if (out.next.public_password != current.public_password) {
    bool named = false;
    for (const std::string& name : out.secrets_replaced) named = named || name == "server.public.password";
    if (!named) out.secrets_replaced.emplace_back("server.public.password");
  }
  // another server or account is somebody else to send an order to: the switch of the orders goes off
  // and the password kept for the old server is never offered to the new one: when the file moves the screen to another server and brings no password of its own, the
  // saved one is dropped (and named among the passwords that change), so it has to be typed again
  const bool server_moved = out.next.host != current.host || out.next.port != current.port || out.next.tls != current.tls || out.next.fingerprint != current.fingerprint || out.next.user != current.user;
  if (server_moved && out.next.password == current.password && !current.password.empty()) {
    out.next.password.clear();
    out.secrets_replaced.emplace_back("server.password");
  }
  const PanelConfig& next = out.next;
  if (next.host != current.host || next.port != current.port || next.tls != current.tls || next.fingerprint != current.fingerprint || next.user != current.user || next.password != current.password ||
      next.public_on != current.public_on || next.public_host != current.public_host || next.public_port != current.public_port || next.public_fingerprint != current.public_fingerprint ||
      next.public_password != current.public_password)
    out.next.battery_orders = false;
  return out;
}

}  // namespace armor::solarhmi::backup
