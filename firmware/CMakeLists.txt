cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Every component that includes LVGL (lvgl itself, esp_lvgl_port, core/ and main) reads the same configuration.
idf_build_set_property(COMPILE_DEFINITIONS "LV_CONF_PATH=${CMAKE_CURRENT_LIST_DIR}/main/lv_conf.h" APPEND)

project(lifepad)
