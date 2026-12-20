#!/usr/bin/env python3
"""The two web servers of the screen (HTTPS and HTTP) answer the same pages, and the TLS one speaks HTTP/1.1 only (ARMOR-NODE-SOLAR-HMI).

Reads main/web_panel.cpp and core/web_api.hpp as text, because the server itself only runs on the board:
  * every URI handler of both servers is registered by the one function that walks the table kEndpoints, so no path exists on one scheme only;
  * both servers are given that function, with the scheme of each in the user context;
  * the TLS handshake offers the list kAlpnProtocols, and that list holds "http/1.1" and never "h2";
  * the plain server is only started while `web.http` is on, and the Secure attribute of the cookie depends on the scheme.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
server = (ROOT / "main" / "web_panel.cpp").read_text(encoding="utf-8")
api = (ROOT / "core" / "web_api.hpp").read_text(encoding="utf-8")
problems = []


def need(condition, text):
    if not condition:
        problems.append(text)


calls = re.findall(r"httpd_register_uri_handler\(([^,]+),", server)
need(calls == ["server"], f"httpd_register_uri_handler must be called once, with the server given to register_endpoints (found {calls})")
need(len(re.findall(r"register_endpoints\(g_server, &kSchemeHttps\)", server)) == 1, "the HTTPS server does not register the table of endpoints")
need(len(re.findall(r"register_endpoints\(g_plain, &kSchemeHttp\)", server)) == 1, "the HTTP server does not register the table of endpoints")
need("for (const Endpoint& endpoint : kEndpoints)" in server, "register_endpoints does not walk kEndpoints")
need(len(re.findall(r"\.on_get|on_get;|on_post;", server)) >= 1 and server.count("uri.handler = endpoint.method == Method::kGet ? on_get : on_post;") == 1, "both servers must share on_get and on_post")
need("ssl.alpn_protos = kAlpnProtocols;" in server, "the TLS server does not offer kAlpnProtocols")
need("config.web_http" in server and "config.web_http && start_plain()" in server, "the plain server is not tied to web.http")
need("if (!g_pages.settings().web_edit)" in server, "a change must be refused while web.edit is off")
need(server.index("if (!g_pages.settings().web_edit)") < server.index("g_pages.change(body"), "web.edit is asked before a change is taken")
need("secure_of(request)" in server and server.count("cookie_value(") >= 2, "the cookie must follow the scheme")
need("max_uri_handlers = kEndpointCount" in server, "the servers must have room for the whole table")
alpn = re.search(r"kAlpnProtocols\[\]\s*=\s*\{([^}]*)\}", api)
need(alpn is not None, "kAlpnProtocols is missing from core/web_api.hpp")
if alpn:
    names = re.findall(r'"([^"]*)"', alpn.group(1))
    need(names == ["http/1.1"], f"kAlpnProtocols must be exactly http/1.1 (found {names})")
    need("h2" not in alpn.group(1), "h2 must not be offered")
need(re.search(r"kEndpoints\[\]\s*=\s*\{\{Method::kGet, \"/\*\"\}, \{Method::kPost, \"/\*\"\}\}", api) is not None, "kEndpoints must be one GET and one POST of /*")

if problems:
    for problem in problems:
        print("WEB_SERVERS=FAIL", problem)
    sys.exit(1)
print("WEB_SERVERS=PASS the HTTPS and HTTP servers register the same table; TLS offers http/1.1 only")
