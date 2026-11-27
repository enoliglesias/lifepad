idf_component_register(SRCS "main.c" "board.c" "display.c"
                       INCLUDE_DIRS ".")
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
