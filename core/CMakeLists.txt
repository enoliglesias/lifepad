# Warnings are errors for the project's own targets only; LVGL and SDL2 keep their own flags. The sources are UTF-8
# (the Spanish texts), which MSVC only assumes with /utf-8.
function(lifepad_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX /utf-8)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Werror)
    endif()
endfunction()

# Pure game logic: no LVGL, so it is unit-testable on the host.
add_library(lifepad_core STATIC src/game.c src/format.c src/settings.c src/dice.c src/stats.c src/history.c src/match.c src/save.c src/battery.c src/records.c src/text.c src/sound.c src/archive.c src/backup.c src/wifi.c src/update.c src/shots.c src/clock.c src/export.c src/power.c src/remote.c)
target_include_directories(lifepad_core PUBLIC include)
lifepad_warnings(lifepad_core)

foreach(module game format settings dice stats history match save battery records text sound archive backup wifi update shots clock export power remote)
    add_executable(test_${module} tests/test_${module}.c)
    target_link_libraries(test_${module} PRIVATE lifepad_core)
    lifepad_warnings(test_${module})
    add_test(NAME ${module} COMMAND test_${module})
endforeach()

# Screens and generated assets: depend on the `lvgl` target provided by the simulator or the firmware build.
file(GLOB LIFEPAD_ASSETS CONFIGURE_DEPENDS assets/*.c)
add_library(lifepad_ui STATIC
    src/ui.c src/ui_theme.c src/ui_menu.c src/ui_tools.c src/ui_table.c src/ui_sheets.c src/ui_history.c src/ui_player.c src/ui_leave.c src/ui_match.c src/ui_settings.c src/ui_battery.c src/ui_records.c src/ui_card.c src/ui_wifi.c src/ui_power.c src/ui_remote.c
    ${LIFEPAD_ASSETS})
target_include_directories(lifepad_ui PRIVATE assets)
target_link_libraries(lifepad_ui PUBLIC lifepad_core lvgl)
lifepad_warnings(lifepad_ui)
