// ARMOR-NODE-SOLAR-HMI host tests - the sealing of the secrets the screen keeps in flash (core/secret_seal.hpp): the cipher against the published test vectors of RFC 8439, the refusal of every
// change of a sealed value, the sealing of only the secrets of a JSON document, and the record that holds the key.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "check.hpp"
#include "json.hpp"
#include "secret_seal.hpp"

using namespace armor;

namespace {

std::string hex_of(const std::uint8_t* data, std::size_t n) {
  static const char digits[] = "0123456789abcdef";
  std::string out;
  for (std::size_t i = 0; i < n; ++i) { out += digits[data[i] >> 4]; out += digits[data[i] & 15]; }
  return out;
}

std::uint8_t g_counter = 0;
void test_nonce(std::uint8_t nonce[12]) {
  ++g_counter;
  for (int i = 0; i < 12; ++i) nonce[i] = static_cast<std::uint8_t>(g_counter * 7 + i);
}

void test_cipher_vectors() {
  // RFC 8439 2.5.2: Poly1305 of a message with a given one-time key
  const std::uint8_t poly_key[32] = {0x85, 0xd6, 0xbe, 0x78, 0x57, 0x55, 0x6d, 0x33, 0x7f, 0x44, 0x52, 0xfe, 0x42, 0xd5, 0x06, 0xa8, 0x01, 0x03, 0x80, 0x8a, 0xfb, 0x0d, 0xb2, 0xfd, 0x4a, 0xbf, 0xf6, 0xaf, 0x41, 0x49, 0xf5, 0x1b};
  const std::array<std::uint8_t, 16> tag = seal::detail::poly1305(poly_key, "Cryptographic Forum Research Group");
  CHECK(hex_of(tag.data(), tag.size()) == "a8061dc1305136c6c22b8baf0c0127a9");
  // RFC 8439 2.3.2: one block of the ChaCha20 stream
  seal::Key block_key;
  for (std::size_t i = 0; i < 32; ++i) block_key[i] = static_cast<std::uint8_t>(i);
  const std::uint8_t block_nonce[12] = {0, 0, 0, 9, 0, 0, 0, 0x4a, 0, 0, 0, 0};
  std::uint8_t block[64];
  seal::detail::chacha_block(block_key, 1, block_nonce, block);
  CHECK(hex_of(block, 16) == "10f1e7e4d13b5915500fdd1fa32071c4");
  // RFC 8439 2.8.2: the whole AEAD
  seal::Key key;
  for (std::size_t i = 0; i < 32; ++i) key[i] = static_cast<std::uint8_t>(0x80 + i);
  const std::uint8_t nonce[12] = {0x07, 0, 0, 0, 0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47};
  const std::string aad("\x50\x51\x52\x53\xc0\xc1\xc2\xc3\xc4\xc5\xc6\xc7", 12);
  const std::string plain = "Ladies and Gentlemen of the class of '99: If I could offer you only one tip for the future, sunscreen would be it.";
  const std::string sealed = seal::encrypt(key, nonce, aad, plain);
  CHECK(sealed.size() == plain.size() + 16);
  CHECK(hex_of(reinterpret_cast<const std::uint8_t*>(sealed.data()), 16) == "d31a8d34648e60db7b86afbc53ef7ec2");
  CHECK(hex_of(reinterpret_cast<const std::uint8_t*>(sealed.data()) + plain.size(), 16) == "1ae10b594f09e26a7e902ecbd0600691");
  std::string back;
  CHECK(seal::decrypt(key, nonce, aad, sealed, back) && back == plain);
  // any change is refused: the cipher text, the tag, the name, the key, the nonce, a cut value
  std::string bad = sealed;
  bad[3] = static_cast<char>(bad[3] ^ 1);
  CHECK(!seal::decrypt(key, nonce, aad, bad, back) && back.empty());
  bad = sealed;
  bad[sealed.size() - 1] = static_cast<char>(bad[sealed.size() - 1] ^ 0x80);
  CHECK(!seal::decrypt(key, nonce, aad, bad, back) && back.empty());
  CHECK(!seal::decrypt(key, nonce, "other", sealed, back) && back.empty());
  seal::Key other = key;
  other[0] ^= 1;
  CHECK(!seal::decrypt(other, nonce, aad, sealed, back) && back.empty());
  std::uint8_t other_nonce[12];
  for (int i = 0; i < 12; ++i) other_nonce[i] = nonce[i];
  other_nonce[11] ^= 1;
  CHECK(!seal::decrypt(key, other_nonce, aad, sealed, back) && back.empty());
  CHECK(!seal::decrypt(key, nonce, aad, std::string(15, 'x'), back) && back.empty());   // shorter than a tag
  CHECK(!seal::decrypt(key, nonce, aad, sealed.substr(0, sealed.size() - 1), back));    // the last byte of the tag missing
  // an empty text still has its tag, and the tag is checked
  const std::string empty_sealed = seal::encrypt(key, nonce, aad, "");
  CHECK(empty_sealed.size() == 16 && seal::decrypt(key, nonce, aad, empty_sealed, back) && back.empty());
  CHECK(!seal::decrypt(key, nonce, "x", empty_sealed, back));
  // every length around the block sizes round-trips
  for (std::size_t n = 0; n < 200; ++n) {
    const std::string text(n, 'q');
    std::string out;
    CHECK(seal::decrypt(key, nonce, "", seal::encrypt(key, nonce, "", text), out) && out == text);
  }
}

void test_values_and_json() {
  seal::Key key;
  for (std::size_t i = 0; i < 32; ++i) key[i] = static_cast<std::uint8_t>(i * 5 + 1);
  std::uint8_t nonce[12];
  test_nonce(nonce);
  const std::string sealed = seal::seal_value(key, nonce, "users", "[{\"name\":\"ana\"}]");
  CHECK(seal::is_sealed(sealed) && sealed.rfind("enc1:", 0) == 0 && sealed.find("ana") == std::string::npos && sealed.find_first_of("\"\\ ") == std::string::npos);
  std::string out;
  CHECK(seal::open_value(key, sealed, "users", out) == seal::Open::kOpened && out == "[{\"name\":\"ana\"}]");
  CHECK(seal::open_value(key, sealed, "setup_code", out) == seal::Open::kBad && out.empty());
  CHECK(seal::open_value(key, "plain text", "users", out) == seal::Open::kPlain && out == "plain text");
  CHECK(seal::open_value(key, "enc1:%%%", "users", out) == seal::Open::kBad && out.empty());
  CHECK(seal::open_value(key, "enc1:", "users", out) == seal::Open::kPlain);   // a bare prefix is not a sealed value
  CHECK(seal::open_value(key, "enc1:AAAA", "users", out) == seal::Open::kBad);   // too short to hold a nonce and a tag
  CHECK(!seal::is_sealed("") && !seal::is_sealed("enc1") && !seal::is_sealed("enc1:") && !seal::is_sealed("ENC1:abc") && seal::is_sealed("enc1:a"));
  // JSON: only the secrets
  const std::string doc = "{\"node\":{\"id\":\"a1\",\"name\":\"Door\"},\"sta\":{\"ssid\":\"Home\",\"password\":\"p\\\"w\\\\d\",\"backup\":[{\"ssid\":\"B\",\"password\":\"two\"},{\"ssid\":\"C\",\"password\":\"\"}]},"
                          "\"mqtt\":{\"uri\":\"mqtts://b:8883\",\"username\":\"u\",\"password\":\"mq\"},\"panel\":{\"pin\":\"1234\",\"count\":12},\"list\":[\"password\",\"x\"],\"ok\":true}";
  const std::string sealed_doc = seal::seal_json(key, doc, test_nonce);
  CHECK(sealed_doc != doc && sealed_doc.find("two") == std::string::npos && sealed_doc.find("\"mq\"") == std::string::npos && sealed_doc.find("1234") == std::string::npos && sealed_doc.find("w\\\\d") == std::string::npos);
  CHECK(sealed_doc.find("\"ssid\":\"Home\"") != std::string::npos && sealed_doc.find("mqtts://b:8883") != std::string::npos && sealed_doc.find("\"username\":\"u\"") != std::string::npos && sealed_doc.find("\"name\":\"Door\"") != std::string::npos);
  CHECK(sealed_doc.find("\"password\":\"\"") != std::string::npos && sealed_doc.find("[\"password\",\"x\"]") != std::string::npos);   // an empty secret and a list of strings are left alone
  json::Value parsed;
  CHECK(json::parse(sealed_doc, parsed));   // still JSON
  CHECK(seal::json_has_sealed(sealed_doc) && !seal::json_has_sealed(doc));
  std::string opened;
  CHECK(seal::open_json(key, sealed_doc, opened) == seal::Open::kOpened && opened == doc);
  CHECK(seal::open_json(key, doc, opened) == seal::Open::kPlain && opened == doc);
  // sealing again does not seal twice
  CHECK(seal::seal_json(key, sealed_doc, test_nonce) == sealed_doc);
  // a wrong key, or a value moved under another name, is refused whole
  seal::Key other = key;
  other[31] ^= 0x40;
  CHECK(seal::open_json(other, sealed_doc, opened) == seal::Open::kBad && opened.empty());
  const std::size_t at = sealed_doc.find("\"pin\":\"enc1:");
  CHECK(at != std::string::npos);
  std::string moved = sealed_doc;
  moved.replace(at + 1, 3, "key");
  CHECK(seal::open_json(key, moved, opened) == seal::Open::kBad && opened.empty());
  // a document that is not JSON (an unterminated string) is returned as it came, sealing and opening
  CHECK(seal::seal_json(key, "{\"password\":\"abc", test_nonce) == "{\"password\":\"abc");
  CHECK(seal::open_json(key, "{\"password\":\"enc1:abc", opened) == seal::Open::kPlain && opened == "{\"password\":\"enc1:abc");
  CHECK(seal::seal_json(key, "", test_nonce).empty());
  CHECK(seal::seal_json(key, "{}", test_nonce) == "{}");
  CHECK(seal::open_json(key, "{}", opened) == seal::Open::kPlain && opened == "{}");
  CHECK(!seal::json_has_sealed("") && !seal::json_has_sealed("{\"password\":\"abc"));
  // a sealed value that was cut is refused, not read as plain text
  const std::size_t start = sealed_doc.find("enc1:");
  CHECK(start != std::string::npos);
  std::string cut = sealed_doc;
  cut.erase(start + 12, 4);   // still the shape of a sealed value, three bytes shorter
  CHECK(seal::open_json(key, cut, opened) == seal::Open::kBad && opened.empty());
  // the names that hold a secret
  CHECK(seal::secret_name("password") && seal::secret_name("zone_feed_key") && seal::secret_name("Token") && seal::secret_name("pin") && seal::secret_name("psk") && seal::secret_name("SALT") && seal::secret_name("pass_hash"));
  CHECK(!seal::secret_name("ssid") && !seal::secret_name("name") && !seal::secret_name("") && !seal::secret_name("uri"));
}

void test_key_record_and_steps() {
  seal::Key key;
  for (std::size_t i = 0; i < 32; ++i) key[i] = static_cast<std::uint8_t>(0xA0 ^ i);
  const std::array<std::uint8_t, seal::kRecordBytes> record = seal::key_record(key);
  seal::Key read{};
  CHECK(seal::parse_key_record(record.data(), record.size(), read) && read == key);
  std::array<std::uint8_t, seal::kRecordBytes> torn = record;
  torn[20] ^= 1;
  CHECK(!seal::parse_key_record(torn.data(), torn.size(), read));            // a changed key does not match its check
  torn = record;
  torn[41] ^= 1;
  CHECK(!seal::parse_key_record(torn.data(), torn.size(), read));            // a changed check
  torn = record;
  torn[0] = 'X';
  CHECK(!seal::parse_key_record(torn.data(), torn.size(), read));            // another magic
  std::array<std::uint8_t, seal::kRecordBytes> erased;
  erased.fill(0xFF);
  CHECK(!seal::parse_key_record(erased.data(), erased.size(), read));        // erased flash
  const std::array<std::uint8_t, seal::kRecordBytes> zero = seal::key_record(seal::Key{});
  CHECK(!seal::parse_key_record(zero.data(), zero.size(), read));            // an all-zero key is never a key
  CHECK(!seal::parse_key_record(record.data(), seal::kRecordBytes - 1, read));
  CHECK(!seal::parse_key_record(record.data(), 0, read));
  CHECK(read == key);   // a refused record leaves the key as it was
  // what is done with a stored value (the migration in both directions, and nothing when it is already right)
  CHECK(seal::step_for(true, false) == seal::Step::kSeal && seal::step_for(false, true) == seal::Step::kOpen);
  CHECK(seal::step_for(true, true) == seal::Step::kNothing && seal::step_for(false, false) == seal::Step::kNothing);
  CHECK(!seal::wanted(false, false) && seal::wanted(true, false) && seal::wanted(false, true) && seal::wanted(true, true));
}

}  // namespace

int main() {
  test_cipher_vectors();
  test_values_and_json();
  test_key_record_and_steps();
  FINISH("test_secret_seal");
}
