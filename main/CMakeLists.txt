# ARMOR-NODE-SOLAR-HMI main component: the board, the screen and the start. It names no requirement, so that it sees every component and the managed ones.
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
file(GLOB SOLAR_FONTS "${CMAKE_CURRENT_LIST_DIR}/fonts/*.c")
# The page loads one script, app.js (index.html is a copy of the shared one): the words of text.js and the battery labels of labels.js are joined in front of it at configure time,
# as the node panels do. Without them app.js stops at its first word and the browser shows an empty page. (Not in the early pass that only collects the requirements.)
# The four files the server sends are then packed with gzip (tools/pack_panel.py) and carried as they are: the server answers with `Content-Encoding: gzip`, which takes about
# a third of the room in the image.
set(SOLAR_PANEL_APP "${CMAKE_CURRENT_BINARY_DIR}/panel/app.js")
set(SOLAR_PANEL_PACKED "${CMAKE_CURRENT_BINARY_DIR}/panel_gz")
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
  file(READ "${CMAKE_CURRENT_LIST_DIR}/../panel/text.js" SOLAR_PANEL_TEXT)
  file(READ "${CMAKE_CURRENT_LIST_DIR}/../panel/labels.js" SOLAR_PANEL_LABELS)
  file(READ "${CMAKE_CURRENT_LIST_DIR}/../panel/app.js" SOLAR_PANEL_CODE)
  file(WRITE "${SOLAR_PANEL_APP}" "${SOLAR_PANEL_TEXT}
${SOLAR_PANEL_LABELS}
${SOLAR_PANEL_CODE}")
  idf_build_get_property(SOLAR_PYTHON PYTHON)
  execute_process(COMMAND "${SOLAR_PYTHON}" "${CMAKE_CURRENT_LIST_DIR}/../tools/pack_panel.py" "${SOLAR_PANEL_PACKED}"
                          "${CMAKE_CURRENT_LIST_DIR}/../panel/index.html" "${SOLAR_PANEL_APP}" "${CMAKE_CURRENT_LIST_DIR}/../panel/text.js" "${CMAKE_CURRENT_LIST_DIR}/../panel/style.css"
                  RESULT_VARIABLE SOLAR_PANEL_PACK_RESULT)
  if(NOT SOLAR_PANEL_PACK_RESULT EQUAL 0)
    message(FATAL_ERROR "tools/pack_panel.py could not pack the web pages")
  endif()
endif()
idf_component_register(SRCS "app_main.cpp" "board.c" "board_info.cpp" "log_buffer.cpp" "crash_report.cpp" "diag_ui.cpp" "emblem.cpp" "gateway_rescue.cpp" "link.cpp" "motion.cpp" "ota.cpp" "serial_console.cpp" "store.cpp" "tester_port.cpp" "tester_store.cpp" "tester_ui.cpp" "ui.cpp" "update_check.cpp" "tls_cert.cpp" "web_panel.cpp" "web_files.cpp" "sd_card.cpp" "fw_files.cpp" "sd_tools.cpp" "radio_ota.cpp" "scan_ui.cpp" "service_ui.cpp" "service_store.cpp" "order_store.cpp" "camera.cpp" "wifi_watch.cpp" "wifi_stats.cpp" "server_firmware.cpp" "battery.cpp" "audio.cpp" ${SOLAR_FONTS}
                       INCLUDE_DIRS "." "../core" ".."
                       EMBED_FILES "${SOLAR_PANEL_PACKED}/index.html.gz" "${SOLAR_PANEL_PACKED}/app.js.gz" "${SOLAR_PANEL_PACKED}/text.js.gz" "${SOLAR_PANEL_PACKED}/style.css.gz"
                       EMBED_TXTFILES "voice_config.json")
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
  set_property(DIRECTORY "${COMPONENT_DIR}" APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/../panel/text.js" "${CMAKE_CURRENT_LIST_DIR}/../panel/labels.js" "${CMAKE_CURRENT_LIST_DIR}/../panel/app.js"
                                                               "${CMAKE_CURRENT_LIST_DIR}/../panel/index.html" "${CMAKE_CURRENT_LIST_DIR}/../panel/style.css" "${CMAKE_CURRENT_LIST_DIR}/../tools/pack_panel.py")
endif()
# LVGL calls these of board.c (CONFIG_LV_USE_CUSTOM_MALLOC): the linker has to take them before it looks for them
target_link_libraries(${COMPONENT_LIB} INTERFACE "-u lv_mem_init")
