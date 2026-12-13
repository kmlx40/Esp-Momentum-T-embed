cmake_minimum_required(VERSION 3.16)

option(MOMENTUM_DUALBOOT "Build the T-Embed CC1101 Bruce companion profile" OFF)
if(MOMENTUM_DUALBOOT)
    if(NOT FLIPPER_BOARD STREQUAL "lilygo_t_embed_cc1101")
        message(FATAL_ERROR "Dual boot is only supported on LilyGo T-Embed CC1101")
    endif()
    add_compile_definitions(MOMENTUM_DUALBOOT=1)
endif()
set(ENV{MOMENTUM_DUALBOOT} "${MOMENTUM_DUALBOOT}")

set(EXTRA_COMPONENT_DIRS "components")

# ---------------------------------------------------------------------------
# Patch libnet80211.a to allow raw TX of deauth/disassoc management frames.
# The closed-source WiFi blob rejects frame types 0xC0/0xA0; we patch
# ieee80211_raw_frame_sanity_check() to return 0. Idempotent — skips if
# already patched.  Runs at configure time (before library path resolution).
# ---------------------------------------------------------------------------
set(_wifi_lib "$ENV{IDF_PATH}/components/esp_wifi/lib/esp32s3/libnet80211.a")
find_program(_xt_ar NAMES xtensa-esp32s3-elf-ar
    PATHS "$ENV{IDF_TOOLS_PATH}/tools/xtensa-esp-elf/*/xtensa-esp-elf/bin"
          "$ENV{USERPROFILE}/.espressif/tools/xtensa-esp-elf/*/xtensa-esp-elf/bin"
          "$ENV{HOME}/.espressif/tools/xtensa-esp-elf/*/xtensa-esp-elf/bin")
find_program(_xt_objcopy NAMES xtensa-esp32s3-elf-objcopy
    PATHS "$ENV{IDF_TOOLS_PATH}/tools/xtensa-esp-elf/*/xtensa-esp-elf/bin"
          "$ENV{USERPROFILE}/.espressif/tools/xtensa-esp-elf/*/xtensa-esp-elf/bin"
          "$ENV{HOME}/.espressif/tools/xtensa-esp-elf/*/xtensa-esp-elf/bin")

if(_xt_ar AND _xt_objcopy AND EXISTS "${_wifi_lib}")
    find_program(PYTHON_EXECUTABLE NAMES python3 python)
    if(PYTHON_EXECUTABLE)
        execute_process(
            COMMAND "${PYTHON_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/patch_wifi_lib.py"
                "${_wifi_lib}" "${_xt_objcopy}" "${_xt_ar}" "${_wifi_lib}"
            RESULT_VARIABLE _patch_rc OUTPUT_VARIABLE _patch_out ERROR_VARIABLE _patch_err)
        if(_patch_rc EQUAL 0)
            message(STATUS "${_patch_out}")
        else()
            message(WARNING "WiFi lib patch failed: ${_patch_err}")
        endif()
    endif()
endif()

# ---------------------------------------------------------------------------
# App-Descriptor-Version (esp_app_desc_t.version) aus der zentralen Port-Version
# in components/toolbox/fw_version.h. Damit traegt jede furi_esp32.bin ihre
# Versionsnummer im Image-Header (Offset 0x30) — qT-Embed liest sie vor dem
# Flashen, der OTA-Updater schreibt sie nach dem Flashen in /ext/.fw_version.
# Ohne PROJECT_VER wuerde ESP-IDF "git describe" eintragen.
# ---------------------------------------------------------------------------
file(STRINGS "${CMAKE_SOURCE_DIR}/components/toolbox/fw_version.h" _furi_ver_line
    REGEX "^#define[ \t]+FURI_ESP32_VERSION[ \t]+\"")
string(REGEX REPLACE ".*\"([^\"]+)\".*" "\\1" PROJECT_VER "${_furi_ver_line}")
if(NOT PROJECT_VER)
    message(FATAL_ERROR "FURI_ESP32_VERSION not found in components/toolbox/fw_version.h")
endif()
set(_furi_ver_clean "${PROJECT_VER}")
message(STATUS "Firmware version (PROJECT_VER): ${PROJECT_VER}")
if(MOMENTUM_DUALBOOT)
    string(APPEND PROJECT_VER "-db1")
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# Keep ESP-IDF project_name="furi_esp32" in esp_app_desc so Bruce 1.17 Dual Boot
# and FW OTA recognize Momentum, while also emitting tembed_momentum_kmlx_v2.1.0.bin.
project(furi_esp32)

if(TARGET gen_project_binary)
    add_custom_command(
        TARGET gen_project_binary POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_BINARY_DIR}/furi_esp32.bin"
            "${CMAKE_BINARY_DIR}/tembed_momentum_kmlx_v${_furi_ver_clean}.bin"
    )
endif()
