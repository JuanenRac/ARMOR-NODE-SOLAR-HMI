# ARMOR-NODE-SOLAR-HMI main component: the board, the screen and the start. It names no requirement, so that it sees every component and the managed ones.
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
file(GLOB SOLAR_FONTS "${CMAKE_CURRENT_LIST_DIR}/fonts/*.c")
idf_component_register(SRCS "app_main.cpp" "board.c" "crash_report.cpp" "diag_ui.cpp" "gateway_rescue.cpp" "link.cpp" "ota.cpp" "serial_console.cpp" "store.cpp" "tester_port.cpp" "tester_store.cpp" "tester_ui.cpp" "ui.cpp" "update_check.cpp" "tls_cert.cpp" "web_panel.cpp" ${SOLAR_FONTS}
                       INCLUDE_DIRS "." "../core" ".."
                       EMBED_TXTFILES "../panel/index.html" "../panel/app.js" "../panel/text.js" "../panel/style.css")
# LVGL calls these of board.c (CONFIG_LV_USE_CUSTOM_MALLOC): the linker has to take them before it looks for them
target_link_libraries(${COMPONENT_LIB} INTERFACE "-u lv_mem_init")
