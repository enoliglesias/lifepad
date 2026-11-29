cmake_minimum_required(VERSION 3.20)
project(lifepad_sim C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

include(FetchContent)

# SDL2 is built from source so no manual install is needed (on Linux it needs the X11 or Wayland headers).
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL2
    URL https://github.com/libsdl-org/SDL/archive/refs/tags/release-2.30.9.tar.gz)

set(LV_CONF_PATH "${CMAKE_CURRENT_SOURCE_DIR}/lv_conf.h" CACHE STRING "" FORCE)
set(LV_CONF_BUILD_DISABLE_EXAMPLES ON CACHE BOOL "" FORCE)
set(LV_CONF_BUILD_DISABLE_DEMOS ON CACHE BOOL "" FORCE)
set(LV_CONF_BUILD_DISABLE_THORVG_INTERNAL ON CACHE BOOL "" FORCE)
# LVGL's CMake marks its global data as dllimport for MSVC consumers, so it must be a DLL there; elsewhere it
# stays a static library.
if(MSVC)
    set(BUILD_SHARED_LIBS ON CACHE BOOL "" FORCE)
endif()
# Keeps lvgl.dll next to lifepad_sim.exe.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
FetchContent_Declare(lvgl
    URL https://github.com/lvgl/lvgl/archive/refs/tags/v9.2.2.tar.gz)

FetchContent_MakeAvailable(SDL2 lvgl)
target_link_libraries(lvgl PUBLIC SDL2::SDL2-static)

enable_testing()
add_subdirectory(../core core)

add_executable(lifepad_sim main.c)
target_link_libraries(lifepad_sim PRIVATE lifepad_ui SDL2::SDL2-static)
lifepad_warnings(lifepad_sim)
