// ARMOR-NODE-SOLAR-HMI host tests - the paths of the file manager cannot leave the card, and the card is off by default.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include <string>

#include "check.hpp"
#include "panel_config.hpp"
#include "panel_console.hpp"
#include "sd_path.hpp"
#include "web_api.hpp"

using namespace armor::solarhmi;

int main() {
  for (const char* good : {"/", "/a", "/firmware/UP2500 v2.bin", "/a/b/c", "/\xC3\xB1.txt", "/..a", "/a.b"}) CHECK(sdpath::clean(good));
  for (const char* bad : {"", "a", "/..", "/a/..", "/../a", "/a//b", "/a/", "//", "/.", "/a\\b", "/a:b", "/a*b", "/a?b", "/a\"b", "/a<b", "/a|b", "/a.", "/a ", "/ a", "/a\nb"})
    CHECK(!sdpath::clean(bad));
  CHECK(!sdpath::clean("/" + std::string(sdpath::kMaxName + 1, 'a')));
  CHECK(!sdpath::clean("/1/2/3/4/5/6/7/8/9"));

  CHECK(sdpath::inside("/a", "/a") && sdpath::inside("/a", "/A/b") && !sdpath::inside("/a", "/ab") && !sdpath::inside("/a/b", "/a"));

  std::string out;
  CHECK(sdpath::query("/api/v1/sd/list?path=%2Ffirmware%2Fa+b", "path", out) && out == "/firmware/a b");
  CHECK(sdpath::query("/x?at=5&path=%2Fa&last=1", "path", out) && out == "/a");
  CHECK(sdpath::query("/x?path=%2F%2e%2e", "path", out) && !sdpath::clean(out));   // an escaped ".." is refused after decoding
  CHECK(!sdpath::query("/x?path=%2", "path", out) && !sdpath::query("/x?path=%00", "path", out) && !sdpath::query("/x?xpath=1", "path", out) && !sdpath::query("/x", "path", out));
  std::uint32_t n = 0;
  CHECK(sdpath::number("4294967295", n) && n == 4294967295u && !sdpath::number("4294967296", n) && !sdpath::number("-1", n) && !sdpath::number("", n));

  CHECK(web::route_of("/api/v1/sd/list?path=%2F") == web::Route::kSdList);
  CHECK(web::route_of("/api/v1/sd/file?path=%2Fa") == web::Route::kSdFile);
  CHECK(web::route_of("/api/v1/sd/upload?path=%2Fa&at=0&last=1") == web::Route::kSdUpload);
  CHECK(web::route_of("/api/v1/sd/mkdir") == web::Route::kSdMkdir && web::route_of("/api/v1/sd/rename") == web::Route::kSdRename && web::route_of("/api/v1/sd/delete") == web::Route::kSdDelete);

  PanelConfig config;
  CHECK(!config.sd_on);   // off by default
  CHECK(console_line(config, "set sdcard on").action == ConsoleAction::kSave && config.sd_on);
  CHECK(read_config(config_json(config)).sd_on && screen_value(config, "sdcard") == "on");
  CHECK(screen_set(config, "sdcard", "off") && !config.sd_on && !read_config("{}").sd_on);
  FINISH("test_sd_path");
}
