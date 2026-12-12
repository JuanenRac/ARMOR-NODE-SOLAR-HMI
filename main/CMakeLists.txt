# ARMOR-NODE-SOLAR-HMI main component: the board, the screen and the start. It names no requirement, so that it sees every component and the managed ones.
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
file(GLOB SOLAR_FONTS "${CMAKE_CURRENT_LIST_DIR}/fonts/*.c")
# The page loads one script, app.js (index.html is a copy of the shared one): the words of text.js and the battery labels of labels.js are joined in front of it at configure time,
# as the node panels do. Without them app.js
# stops at its first word and the browser shows an empty page. (Not in the early pass that only collects the requirements.)
set(SOLAR_PANEL_APP "${CMAKE_CURRENT_BINARY_DIR}/panel/app.js")
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
  file(READ "${CMAKE_CURRENT_LIST_DIR}/../panel/text.js" SOLAR_PANEL_TEXT)
  file(READ "${CMAKE_CURRENT_LIST_DIR}/../panel/labels.js" SOLAR_PANEL_LABELS)
  file(READ "${CMAKE_CURRENT_LIST_DIR}/../panel/app.js" SOLAR_PANEL_CODE)
  file(WRITE "${SOLAR_PANEL_APP}" "${SOLAR_PANEL_TEXT}
${SOLAR_PANEL_LABELS}
${SOLAR_PANEL_CODE}")
endif()
idf_component_register(SRCS "app_main.cpp" "board.c" "board_info.cpp" "log_buffer.cpp" "crash_report.cpp" "diag_ui.cpp" "emblem.cpp" "gateway_rescue.cpp" "link.cpp" "motion.cpp" "ota.cpp" "serial_console.cpp" "store.cpp" "tester_port.cpp" "tester_store.cpp" "tester_ui.cpp" "ui.cpp" "update_check.cpp" "tls_cert.cpp" "web_panel.cpp" "web_files.cpp" "sd_card.cpp" "fw_files.cpp" "sd_tools.cpp" "radio_ota.cpp" "scan_ui.cpp" "service_ui.cpp" "service_store.cpp" "camera.cpp" ${SOLAR_FONTS}
                       INCLUDE_DIRS "." "../core" ".."
                       EMBED_TXTFILES "../panel/index.html" "${SOLAR_PANEL_APP}" "../panel/text.js" "../panel/style.css")
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
  set_property(DIRECTORY "${COMPONENT_DIR}" APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/../panel/text.js" "${CMAKE_CURRENT_LIST_DIR}/../panel/labels.js" "${CMAKE_CURRENT_LIST_DIR}/../panel/app.js")
endif()
# LVGL calls these of board.c (CONFIG_LV_USE_CUSTOM_MALLOC): the linker has to take them before it looks for them
target_link_libraries(${COMPONENT_LIB} INTERFACE "-u lv_mem_init")
