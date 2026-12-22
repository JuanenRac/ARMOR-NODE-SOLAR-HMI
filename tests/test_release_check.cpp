// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// The look for a newer release on GitHub: the tag, the address built for this board and the redirects a download may follow.
#include <string>

#include "check.hpp"
#include "release_check.hpp"
#include "semver.hpp"
#include "update_policy.hpp"

using namespace armor::solarhmi;

int main() {
  // the tag of the answer
  CHECK(release_check::tag_of(R"({"url":"x","tag_name":"v0.0.5","name":"A"})") == "v0.0.5");
  CHECK(release_check::tag_of(R"({"tag_name": "0.8.0.1"})") == "0.8.0.1");
  CHECK(release_check::tag_of("{}") == "");
  CHECK(release_check::tag_of(R"({"tag_name":5})") == "");
  CHECK(release_check::tag_of(R"({"tag_name":"v0.0.5-rc1"})") == "");           // a pre-release is never offered
  CHECK(release_check::tag_of(R"({"tag_name":"../../evil"})") == "");           // only digits and dots reach an address
  CHECK(release_check::tag_of(R"({"tag_name":"v0.0.5)") == "");                 // cut off
  CHECK(release_check::tag_of(R"({"tag_name":"vv1.0.0"})") == "");
  CHECK(release_check::tag_of(R"({"tag_name":"1.2.3.4.5.6.7.8.9.10.11.12.13"})") == "");
  // newer than the one that runs
  CHECK(release_check::newer_tag(R"({"tag_name":"v0.0.5"})", "0.0.4") == "v0.0.5");
  CHECK(release_check::newer_tag(R"({"tag_name":"v0.0.4"})", "0.0.4").empty());
  CHECK(release_check::newer_tag(R"({"tag_name":"v0.0.3"})", "0.0.4").empty());
  CHECK(release_check::newer_tag("not json", "0.0.4").empty());
  // the address is built here, from the board name the update policy gives
  CHECK(release_check::image_url("v0.0.5", board_name(true, false, true)) ==
        "https://github.com/JuanenRac/ARMOR-NODE-SOLAR-HMI/releases/download/v0.0.5/armor_solar_hmi-jc1060-rev3-newpanel-wifi.bin");
  CHECK(release_check::image_url("v0.0.5", board_name(false, true)) ==
        "https://github.com/JuanenRac/ARMOR-NODE-SOLAR-HMI/releases/download/v0.0.5/armor_solar_hmi-jc1060-rev1-oldpanel.bin");
  // redirects: https and the hosts of GitHub only
  CHECK(release_check::redirect_allowed("https://objects.githubusercontent.com/github-production-release-asset/1?X=2"));
  CHECK(release_check::redirect_allowed("https://release-assets.githubusercontent.com/a/b"));
  CHECK(release_check::redirect_allowed("https://github.com/JuanenRac/x/releases/download/v1/a.bin"));
  CHECK(!release_check::redirect_allowed("http://github.com/a"));
  CHECK(!release_check::redirect_allowed("https://evil.example/github.com/a"));
  CHECK(!release_check::redirect_allowed("https://github.com.evil.example/a"));
  CHECK(!release_check::redirect_allowed("https://user@github.com/a"));
  CHECK(!release_check::redirect_allowed("https://github.com:8443/a"));
  CHECK(!release_check::redirect_allowed("https://githubusercontent.com/a"));
  CHECK(!release_check::redirect_allowed(""));
  // the signed address GitHub redirects a release file to is about 1100 characters long: it is followed and it fits the request buffer
  const std::string signed_url = "https://release-assets.githubusercontent.com/github-production-release-asset/1234567/abcdef01-2345-6789-abcd-ef0123456789?sp=r&sv=2018-11-09&sr=b&spr=https&se=EXPIRY&rscd=attachment%3B+filename%3Darmor_solar_hmi-jc1060-rev3-newpanel-wifi.bin&rsct=application%2Foctet-stream&skoid=" + std::string(750, 'a');
  CHECK(signed_url.size() > 1000 && signed_url.size() < 1200);
  CHECK(release_check::redirect_allowed(signed_url));
  CHECK(static_cast<std::size_t>(release_check::kRequestBuffer) >= signed_url.size() + 512);
  // an address longer than the request buffer holds is not followed, at the limit it is
  const std::string base = "https://release-assets.githubusercontent.com/x?";
  CHECK(release_check::redirect_allowed(base + std::string(release_check::kMaxRedirectUrl - base.size(), 'q')));
  CHECK(!release_check::redirect_allowed(base + std::string(release_check::kMaxRedirectUrl - base.size() + 1, 'q')));
  CHECK(release_check::host_of(signed_url) == "release-assets.githubusercontent.com" && release_check::host_of("https://github.com") == "github.com");
  CHECK(release_check::host_of("http://github.com/a").empty() && release_check::host_of("").empty());
  CHECK(release_check::host_of("https://github.com?x=1") == "github.com" && release_check::host_of("https://github.com#a") == "github.com");
  CHECK(release_check::host_of(signed_url).find("sp=") == std::string_view::npos);   // never the query: it carries a token
  CHECK(release_check::is_redirect(302) && release_check::is_redirect(308) && !release_check::is_redirect(200) && !release_check::is_redirect(304) && !release_check::is_redirect(404));
  CHECK(release_check::kMaxRedirects == 3);

  // the "Location" header is collected from the headers of the answer, one at a time
  {
    release_check::LocationCatcher c;
    c.offer("Content-Type", "text/html");
    CHECK(!c.seen && c.location.empty());   // other headers say nothing
    c.offer("Location", signed_url);
    CHECK(c.seen && !c.too_long && c.location == signed_url && release_check::redirect_allowed(c.location));
  }
  for (const char* name : {"location", "LOCATION", "LoCaTiOn"}) {   // the name has any case
    release_check::LocationCatcher c;
    c.offer(name, "https://github.com/a");
    CHECK(c.seen && c.location == "https://github.com/a");
  }
  {
    release_check::LocationCatcher c;   // longer than any redirect may be: dropped, never cut
    c.offer("Location", base + std::string(release_check::kMaxRedirectUrl, 'q'));
    CHECK(c.seen && c.too_long && c.location.empty());
    c.offer("Location", "https://github.com/a");   // a later one does not take its place
    CHECK(c.location.empty());
    release_check::LocationCatcher edge;   // exactly at the limit it is kept
    edge.offer("Location", base + std::string(release_check::kMaxRedirectUrl - base.size(), 'q'));
    CHECK(!edge.too_long && edge.location.size() == release_check::kMaxRedirectUrl);
  }
  {
    release_check::LocationCatcher c;   // repeated: the first one decides
    c.offer("Location", "https://github.com/first");
    c.offer("Location", "https://release-assets.githubusercontent.com/second");
    CHECK(c.location == "https://github.com/first");
  }
  {
    release_check::LocationCatcher c;   // names that only look like it
    c.offer("Locations", "https://github.com/a");
    c.offer("Content-Location", "https://github.com/a");
    c.offer("", "https://github.com/a");
    CHECK(!c.seen && c.location.empty());
    c.offer("Location", "");   // present but empty
    CHECK(c.seen && c.location.empty() && !release_check::redirect_allowed(c.location));
  }

  // a file that could not be read is told as what it was: no answer, little memory, or not there; never as "no hash"
  CHECK(release_check::fetch_failure(false, false, 0, true) == "low_memory");     // no client made, memory short
  CHECK(release_check::fetch_failure(false, false, 0, false) == "no_connect");
  CHECK(release_check::fetch_failure(true, false, 0, true) == "low_memory");      // the connection did not open, memory short
  CHECK(release_check::fetch_failure(true, false, 0, false) == "no_connect");      // the connection did not open: could not connect
  CHECK(release_check::fetch_failure(true, true, 404, false) == "missing");
  CHECK(release_check::fetch_failure(true, true, 410, false) == "missing");
  CHECK(release_check::fetch_failure(true, true, 500, false) == "http_500");
  CHECK(release_check::fetch_failure(true, true, 403, false) == "http_403");
  CHECK(release_check::fetch_failure(true, true, 0, false) == "no_answer");       // it connected and nothing readable came back
  CHECK(release_check::fetch_failure(true, true, -1, false) == "no_answer");
  for (const int status : {301, 302, 303, 307, 308}) CHECK(release_check::fetch_failure(true, true, status, false) == "redirect_refused");   // a redirect that was not followed
  CHECK(release_check::fetch_failure(true, true, 304, false) == "http_304");
  CHECK(release_check::fetch_failure(true, true, 200, false) == "http_200");   // never asked in practice: 200 is the file
  // the three faults that were all "no answer" are three different codes
  CHECK(release_check::fetch_failure(true, false, 0, false) != release_check::fetch_failure(true, true, 0, false));
  CHECK(release_check::fetch_failure(true, true, 302, false) != release_check::fetch_failure(true, true, 500, false));
  CHECK(release_check::http_status_of("http_403") == 403 && release_check::http_status_of("http_500") == 500 && release_check::http_status_of("http_") == 0);
  CHECK(release_check::http_status_of("http_4x3") == 0 && release_check::http_status_of("no_answer") == 0 && release_check::http_status_of("http_1234") == 0 && release_check::http_status_of("http_99") == 0);
  CHECK(release_check::http_status_of("http_600") == 0 && release_check::http_status_of("") == 0);
  CHECK(release_check::asset_reason("missing", "hash") == "hash_missing");
  CHECK(release_check::asset_reason("missing", "sig") == "sig_missing");
  CHECK(release_check::asset_reason("missing", "image") == "image_missing");
  CHECK(release_check::asset_reason("no_answer", "hash") == "no_answer");
  CHECK(release_check::asset_reason("low_memory", "sig") == "low_memory");
  CHECK(release_check::http_reason(403) == "http_403");
  // only a fault of the connection is tried again
  CHECK(release_check::worth_retrying("no_answer") && release_check::worth_retrying("low_memory") && release_check::worth_retrying("no_connect"));
  CHECK(release_check::worth_retrying("http_500") && release_check::worth_retrying("http_503"));   // a server that is busy for a moment
  CHECK(!release_check::worth_retrying("http_403") && !release_check::worth_retrying("http_429x") && !release_check::worth_retrying("redirect_refused"));
  CHECK(!release_check::worth_retrying("missing") && !release_check::worth_retrying("hash_missing") && !release_check::worth_retrying(""));
  CHECK(release_check::kFetchAttempts >= 2);
  for (int attempt = 0; attempt < 6; ++attempt) CHECK(release_check::retry_wait_ms(attempt) > 0 && release_check::retry_wait_ms(attempt) <= 15000);
  CHECK(release_check::retry_wait_ms(1) > release_check::retry_wait_ms(0));
  // memory: short when either the total or the largest block is under the line
  CHECK(!release_check::memory_low(release_check::kMinFreeInternal, release_check::kMinLargestBlock));
  CHECK(release_check::memory_low(release_check::kMinFreeInternal - 1, release_check::kMinLargestBlock));
  CHECK(release_check::memory_low(release_check::kMinFreeInternal * 4, release_check::kMinLargestBlock - 1));
  CHECK(release_check::memory_low(0, 0));
  // the stack of the look is what a TLS connection needs: not below the 8 KB of the IDF minimum, and not below the install task that also downloads over TLS
  static_assert(release_check::kLookStackBytes >= 8 * 1024, "the task that looks for a release needs the room of a TLS connection");
  static_assert(release_check::kLookStackBytes >= release_check::kInstallStackBytes, "the look is not smaller than the install");
  // the buffers of the client: the redirect address of GitHub (about a thousand characters) must fit the request buffer
  static_assert(release_check::kRequestBuffer >= 2048, "the long address of a redirect of GitHub fits");
  CHECK(release_check::header_buffer_size(0) == release_check::kHeaderBufferInternal);
  CHECK(release_check::header_buffer_size(2 * release_check::kHeaderBufferExternal - 1) == release_check::kHeaderBufferInternal);
  CHECK(release_check::header_buffer_size(2 * release_check::kHeaderBufferExternal) == release_check::kHeaderBufferExternal);
  CHECK(release_check::kHeaderBufferInternal > 512 && release_check::kHeaderBufferInternal < release_check::kHeaderBufferExternal);
  // a look that failed is repeated soon at first, then every ten minutes; one that worked, once a day
  CHECK(release_check::look_wait_ms(0) == 24 * 60 * 60 * 1000);
  CHECK(release_check::look_wait_ms(1) == 30 * 1000 && release_check::look_wait_ms(2) == 60 * 1000 && release_check::look_wait_ms(3) == 120 * 1000);
  CHECK(release_check::look_wait_ms(4) == 300 * 1000 && release_check::look_wait_ms(5) == 600 * 1000 && release_check::look_wait_ms(500) == 600 * 1000);
  for (int failures = 1; failures < 10; ++failures) CHECK(release_check::look_wait_ms(failures) >= release_check::look_wait_ms(failures - 1) || failures == 1);
  // how long ago the last look was
  CHECK(release_check::age_text(-1).empty());
  CHECK(release_check::age_text(0) == "0 s" && release_check::age_text(59) == "59 s");
  CHECK(release_check::age_text(60) == "1 min" && release_check::age_text(3599) == "59 min");
  CHECK(release_check::age_text(3600) == "1 h" && release_check::age_text(86399) == "23 h");
  CHECK(release_check::age_text(86400) == "1 d" && release_check::age_text(86400 * 12) == "12 d");
  CHECK(release_check::look_line(-1, "") == release_check::LookLine::kNever);
  CHECK(release_check::look_line(-1, "no_answer") == release_check::LookLine::kNever);
  CHECK(release_check::look_line(30, "") == release_check::LookLine::kOk);
  CHECK(release_check::look_line(30, "low_memory") == release_check::LookLine::kFailed);
  // comparing versions: three or four numbers, an optional v, nothing else
  {
    namespace sv = armor::semver;
    CHECK(sv::parse("0.8.1").ok && sv::parse("0.8.1").build == 0 && sv::parse("v0.8.1.7").ok && sv::parse("v0.8.1.7").build == 7 && sv::parse("v0.8.1.7").patch == 1);
    for (const char* bad : {"", "v", "1", "1.2", "1.2.", "1.2.3.", ".1.2", "1..2", "1.2.3.4.5", "1.2.3-rc1", "1.2.3+b5", "a.b.c", "1.2.x", " 1.2.3", "1.2.3 ", "vv1.2.3", "1234567.0.0"}) CHECK(!sv::parse(bad).ok);
    CHECK(sv::parse("999999.999999.999999.999999").ok);        // six digits are the most a number may have
    CHECK(sv::is_newer("0.8.2", "0.8.1") && sv::is_newer("0.8.1.1", "0.8.1") && sv::is_newer("0.10.0", "0.9.9") && sv::is_newer("v1.0.0", "0.9.9.9"));
    CHECK(!sv::is_newer("0.8.1", "0.8.1") && !sv::is_newer("0.8.1.0", "0.8.1") && !sv::is_newer("0.8.0", "0.8.1") && !sv::is_newer("0.7.9.9", "0.8.0"));
    CHECK(!sv::is_newer("0.9.0-rc1", "0.8.0") && !sv::is_newer("0.9.0", "garbage") && !sv::is_newer("", ""));   // a pre-release or a version that is not one is never an update
    CHECK(sv::less(sv::parse("0.8.1.9"), sv::parse("0.8.2")) && !sv::less(sv::parse("0.8.2"), sv::parse("0.8.2.0")));
  }
  FINISH("release_check");
}
