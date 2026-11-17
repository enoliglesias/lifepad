# Pure game logic: no LVGL, so it is unit-testable on the host.
add_library(lifepad_core STATIC src/game.c)
target_include_directories(lifepad_core PUBLIC include)

# Screens: depends on the `lvgl` target provided by the simulator or the firmware build.
add_library(lifepad_ui STATIC src/ui.c)
target_link_libraries(lifepad_ui PUBLIC lifepad_core lvgl)

add_executable(test_game tests/test_game.c)
target_link_libraries(test_game PRIVATE lifepad_core)
add_test(NAME game COMMAND test_game)
