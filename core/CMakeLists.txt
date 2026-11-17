# Warnings are errors for the project's own targets only; LVGL and SDL2 keep their own flags.
function(lifepad_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Werror)
    endif()
endfunction()

# Pure game logic: no LVGL, so it is unit-testable on the host.
add_library(lifepad_core STATIC src/game.c src/format.c)
target_include_directories(lifepad_core PUBLIC include)
lifepad_warnings(lifepad_core)

# Screens: depends on the `lvgl` target provided by the simulator or the firmware build.
add_library(lifepad_ui STATIC src/ui.c)
target_link_libraries(lifepad_ui PUBLIC lifepad_core lvgl)
lifepad_warnings(lifepad_ui)

add_executable(test_game tests/test_game.c)
target_link_libraries(test_game PRIVATE lifepad_core)
lifepad_warnings(test_game)
add_test(NAME game COMMAND test_game)

add_executable(test_format tests/test_format.c)
target_link_libraries(test_format PRIVATE lifepad_core)
lifepad_warnings(test_format)
add_test(NAME format COMMAND test_format)
