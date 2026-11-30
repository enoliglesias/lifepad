cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Every component that includes LVGL (lvgl itself, esp_lvgl_port, core/ and main) reads the same configuration.
idf_build_set_property(COMPILE_DEFINITIONS "LV_CONF_PATH=${CMAKE_CURRENT_LIST_DIR}/main/lv_conf.h" APPEND)

# The app's version is UI_VERSION, the one About shows, so the companion page compares the same number.
set(ui_internal "${CMAKE_CURRENT_LIST_DIR}/../core/src/ui_internal.h")
# Read when CMake configures: a change to the header configures again, so the app's version follows it.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${ui_internal}")
file(STRINGS "${ui_internal}" ui_version REGEX "^#define UI_VERSION \"")
string(REGEX REPLACE "^#define UI_VERSION \"([^\"]+)\".*" "\\1" PROJECT_VER "${ui_version}")
if(NOT PROJECT_VER MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "UI_VERSION not found in core/src/ui_internal.h")
endif()

project(lifepad)
