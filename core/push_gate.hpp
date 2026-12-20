// ARMOR-NODE-SOLAR-HMI - who may push a firmware image to the screen from ARMOR Studio (POST /api/v1/update/push): the decision that comes before a single byte of the image is read.
// The route is closed unless the person at the screen (or on the serial console) turned on "Firmware sent from Studio", which is off by default and is never switched from the web access.
// Even then it asks for what the other orders of the web access ask for: a signed-in account and, in a header of its own, the current password of that account (checked with the waits of a
// sign-in, as the factory reset). The image is then installed by the very path of an image sent by a browser (main/ota.cpp install_upload): the signature of the manifest by the key of the
// releases (Ed25519), the SHA-256 of what was written, this program, this board and a newer version; it goes to the OTHER application slot, nothing is set to start unless all of them hold, and
// the new image is on probation until the screen is up (core/update_confirm.hpp), going back to the previous slot when it is not. Pure: tested on a computer (tests/test_push_gate.cpp).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "fw_trust.hpp"

namespace armor::solarhmi::push {

constexpr const char* kPath = "/api/v1/update/push";
constexpr const char* kSignatureHeader = "X-Armor-Signature";   // the signature of the manifest of the image (`<image>.sig2`), as the browser upload sends it
constexpr const char* kPasswordHeader = "X-Armor-Password";     // the current password of the signed-in account
constexpr std::size_t kMaxImageBytes = 0x600000;                // the application slot
constexpr std::size_t kMinImageBytes = 64 * 1024;               // a smaller body is not an image of this program

enum class Refusal { kNone, kOff, kNotSignedIn, kPasswordRequired, kSignatureInvalid, kImageInvalid, kTooBig };

struct Request {
  bool switch_on = false;             // "Firmware sent from Studio" (push_on in the settings)
  bool signed_in = false;
  std::string_view password;          // the header, as it came
  std::string_view signature;         // the header, as it came
  std::size_t length = 0;             // Content-Length
};

// The code of a refusal as the answer says it (and as the pages of the web access have words for it); "" for none.
inline const char* code(Refusal r) {
  switch (r) {
    case Refusal::kOff: return "push_off";
    case Refusal::kNotSignedIn: return "not_signed_in";
    case Refusal::kPasswordRequired: return "password_required";
    case Refusal::kSignatureInvalid: return "signature_invalid";
    case Refusal::kImageInvalid: return "image_invalid";
    case Refusal::kTooBig: return "too_big";
    case Refusal::kNone: break;
  }
  return "";
}

// The HTTP status each refusal is answered with.
inline int status(Refusal r) {
  switch (r) {
    case Refusal::kOff: return 403;
    case Refusal::kNotSignedIn: return 401;
    case Refusal::kPasswordRequired: return 400;
    case Refusal::kSignatureInvalid: return 422;
    case Refusal::kImageInvalid: return 422;
    case Refusal::kTooBig: return 413;
    case Refusal::kNone: break;
  }
  return 200;
}

// What is decided before the password is checked and before the body is read. The order matters: a closed route says nothing else, and nobody who is not signed in learns whether
// the rest of the request was right.
inline Refusal admit(const Request& r) {
  if (!r.switch_on) return Refusal::kOff;
  if (!r.signed_in) return Refusal::kNotSignedIn;
  if (r.password.empty() || r.password.size() > 128) return Refusal::kPasswordRequired;
  std::uint8_t signature[64];
  if (!fw_trust::parse_signature(std::string(r.signature), signature)) return Refusal::kSignatureInvalid;
  if (r.length < kMinImageBytes) return Refusal::kImageInvalid;
  if (r.length > kMaxImageBytes) return Refusal::kTooBig;
  return Refusal::kNone;
}

}  // namespace armor::solarhmi::push
