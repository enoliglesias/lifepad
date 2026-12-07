idf_component_register(SRCS "main.c" "board.c" "display.c" "sdcard.c" "storage.c" "logring.c" "wifi.c" "web.c"
                            "status.c" "update.c" "usblink.c" "rtc.c" "power.c" "remote.c"
                       INCLUDE_DIRS ".")

# The companion page (companion/index.html), gzipped at build time and embedded as _binary_index_html_gz_*.
idf_build_get_property(python PYTHON)
set(page "${CMAKE_CURRENT_LIST_DIR}/../../companion/index.html")
set(page_gz "${CMAKE_CURRENT_BINARY_DIR}/index.html.gz")
add_custom_command(OUTPUT "${page_gz}"
                   COMMAND "${python}" -c
                           "import gzip,sys;open(sys.argv[2],'wb').write(gzip.compress(open(sys.argv[1],'rb').read(),9,mtime=0))"
                           "${page}" "${page_gz}"
                   DEPENDS "${page}"
                   VERBATIM)
add_custom_target(companion_page DEPENDS "${page_gz}")
add_dependencies(${COMPONENT_LIB} companion_page)
target_add_binary_data(${COMPONENT_LIB} "${page_gz}" BINARY)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
