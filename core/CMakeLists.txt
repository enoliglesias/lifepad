# Warnings are errors for the project's own targets only; LVGL and SDL2 keep their own flags.
function(lifepad_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Werror)
    endif()
endfunction()

# Pure game logic: no LVGL, so it is unit-testable on the host.
add_library(lifepad_core STATIC src/game.c src/format.c src/settings.c src/dice.c)
target_include_directories(lifepad_core PUBLIC include)
lifepad_warnings(lifepad_core)

foreach(module game format settings dice)
    add_executable(test_${module} tests/test_${module}.c)
    target_link_libraries(test_${module} PRIVATE lifepad_core)
    lifepad_warnings(test_${module})
    add_test(NAME ${module} COMMAND test_${module})
endforeach()

# Screens: depend on the `lvgl` target provided by the simulator or the firmware build.
add_library(lifepad_ui STATIC src/ui.c)
target_link_libraries(lifepad_ui PUBLIC lifepad_core lvgl)
lifepad_warnings(lifepad_ui)
