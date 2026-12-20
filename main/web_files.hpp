// ARMOR-NODE-SOLAR-HMI - the file manager of the web access over the microSD card (main/web_files.cpp). The caller has already asked for a signed-in browser with changes from the web
// switched on, also to read. NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <string>

#include "esp_http_server.h"
#include "web_api.hpp"

namespace armor::solarhmi::web::files {

struct Answer {
  int status = 200;
  std::string body;
};

Answer list(const char* uri);
// Sends the file as a download (never as a page). `common` adds the headers every answer carries.
esp_err_t download(httpd_req_t* request, void (*common)(httpd_req_t*));
// A piece of an upload as the body: ?path=&at=<bytes already there>&last=0|1.
Answer upload(httpd_req_t* request);
// mkdir, rename (also moves) and delete, from their JSON bodies.
Answer change(Route route, const std::string& body);

}  // namespace armor::solarhmi::web::files
