# core/ (game logic, screens and generated assets) as an ESP-IDF component, held to the same warnings as on the host.
set(core_dir "${CMAKE_CURRENT_LIST_DIR}/../../../core")
file(GLOB core_sources "${core_dir}/src/*.c" "${core_dir}/assets/*.c")

idf_component_register(SRCS ${core_sources}
                       INCLUDE_DIRS "${core_dir}/include"
                       PRIV_INCLUDE_DIRS "${core_dir}/assets")
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
