// ARMOR-NODE-SOLAR-HMI host tests - the gate of a firmware image pushed from ARMOR Studio (core/push_gate.hpp): closed by default, the order of the refusals, the form of the signature and
// the size of the image, the route, and that the switch is never one a browser or an exported file can turn on.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <string>

#include "check.hpp"
#include "panel_config.hpp"
#include "panel_console.hpp"
#include "push_gate.hpp"
#include "web_api.hpp"
#include "web_config.hpp"

using namespace armor::solarhmi;

namespace {
const std::string kSignature(128, 'a');   // 64 bytes as 128 hexadecimal digits: the form of a signature, not a proof of one (the proof is made while the image is written)

push::Request good() {
  push::Request r;
  r.switch_on = true;
  r.signed_in = true;
  r.password = "correct horse";
  r.signature = kSignature;
  r.length = 3 * 1024 * 1024;
  return r;
}
}  // namespace

int main() {
  // nothing is open until the switch is on, and a closed route tells nothing else
  CHECK(push::admit(good()) == push::Refusal::kNone);
  push::Request r = good();
  r.switch_on = false;
  CHECK(push::admit(r) == push::Refusal::kOff);
  r.signed_in = false;
  r.password = "";
  r.length = 1;
  CHECK(push::admit(r) == push::Refusal::kOff);   // off first, whatever else is wrong
  r = good();
  r.signed_in = false;
  CHECK(push::admit(r) == push::Refusal::kNotSignedIn);
  r.signature = "";
  CHECK(push::admit(r) == push::Refusal::kNotSignedIn);   // somebody who is not signed in learns nothing about the rest
  r = good();
  r.password = "";
  CHECK(push::admit(r) == push::Refusal::kPasswordRequired);
  const std::string long_password(129, 'p');
  r.password = long_password;
  CHECK(push::admit(r) == push::Refusal::kPasswordRequired);

  // the signature: 128 hexadecimal digits, upper or lower case, nothing else
  const std::string upper(128, 'F'), short_one(127, 'a'), long_one(129, 'a'), not_hex = std::string(127, 'a') + "g";
  r = good();
  r.signature = upper;
  CHECK(push::admit(r) == push::Refusal::kNone);
  for (const std::string* bad : {&short_one, &long_one, &not_hex}) {
    r.signature = *bad;
    CHECK(push::admit(r) == push::Refusal::kSignatureInvalid);
  }
  r.signature = "";
  CHECK(push::admit(r) == push::Refusal::kSignatureInvalid);

  // the size of the image: the body of a request that is not an image of this program is refused before it is read
  r = good();
  r.length = push::kMinImageBytes - 1;
  CHECK(push::admit(r) == push::Refusal::kImageInvalid);
  r.length = push::kMinImageBytes;
  CHECK(push::admit(r) == push::Refusal::kNone);
  r.length = push::kMaxImageBytes;
  CHECK(push::admit(r) == push::Refusal::kNone);   // as big as the slot
  r.length = push::kMaxImageBytes + 1;
  CHECK(push::admit(r) == push::Refusal::kTooBig);
  r.length = 0;
  CHECK(push::admit(r) == push::Refusal::kImageInvalid);

  // the words and the statuses the answers carry
  CHECK(std::string(push::code(push::Refusal::kOff)) == "push_off" && push::status(push::Refusal::kOff) == 403);
  CHECK(std::string(push::code(push::Refusal::kNotSignedIn)) == "not_signed_in" && push::status(push::Refusal::kNotSignedIn) == 401);
  CHECK(std::string(push::code(push::Refusal::kPasswordRequired)) == "password_required" && push::status(push::Refusal::kPasswordRequired) == 400);
  CHECK(std::string(push::code(push::Refusal::kSignatureInvalid)) == "signature_invalid" && push::status(push::Refusal::kSignatureInvalid) == 422);
  CHECK(std::string(push::code(push::Refusal::kImageInvalid)) == "image_invalid" && push::status(push::Refusal::kImageInvalid) == 422);
  CHECK(std::string(push::code(push::Refusal::kTooBig)) == "too_big" && push::status(push::Refusal::kTooBig) == 413);
  CHECK(std::string(push::code(push::Refusal::kNone)).empty() && push::status(push::Refusal::kNone) == 200);
  CHECK(std::string(push::kSignatureHeader) == "X-Armor-Signature");   // the header the browser upload already uses: one way to send the signature

  // the route is its own, beside the browser's upload, and a plain GET of it is not an image
  CHECK(web::route_of(push::kPath) == web::Route::kPush && web::route_of("/api/v1/update/image") == web::Route::kUpload && web::route_of("/api/v1/update/push?x=1") == web::Route::kPush);
  CHECK(std::string(push::kPath) == "/api/v1/update/push");

  // the switch: off by default, set at the screen or on the console, kept in the settings, and never one a browser may change
  PanelConfig config;
  CHECK(!config.push_on);
  CHECK(console_line(config, "set web.push on").action == ConsoleAction::kSave && config.push_on && screen_value(config, "web.push") == "on");
  CHECK(read_config(config_json(config)).push_on && !read_config("{}").push_on);
  CHECK(screen_set(config, "web.push", "off") && !config.push_on);
  CHECK(!web::plain_key("web.push") && !web::secret_key("web.push"));
  FINISH("test_push_gate");
}
