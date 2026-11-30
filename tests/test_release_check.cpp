// The look for a newer release on GitHub: the tag, the address built for this board and the redirects a download may follow.
#include <string>

#include "check.hpp"
#include "release_check.hpp"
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
  FINISH("release_check");
}
