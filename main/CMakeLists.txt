set(typing_dir "${CMAKE_BINARY_DIR}/keyboard/dot_keyboard/source/examples/settings")
idf_component_register(SRCS "app_main.c" "${typing_dir}/typing.c" "ui.c" "picture.c" "reader_fonts.c" "library.c" "page.cpp" "net.c" "HtmlArticleExtractor.cpp"
    INCLUDE_DIRS "." "${typing_dir}"
    PRIV_REQUIRES dot_keyboard kode kscreen esp_http_client mbedtls esp_timer nvs_flash)
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    include("${CMAKE_CURRENT_LIST_DIR}/../tools/wuffs.cmake")
    target_include_directories(${COMPONENT_LIB} PRIVATE "${WUFFS_DIR}")
    set_source_files_properties(picture.c PROPERTIES COMPILE_OPTIONS "-Os")
endif()

if(NOT CMAKE_BUILD_EARLY_EXPANSION AND DEFINED DOT_PACK_BASE)
    if(NOT DOT_PACK_BASE MATCHES "^https://[^/]+(/.*)?/$")
        message(FATAL_ERROR "DOT_PACK_BASE must be an HTTPS directory ending in /")
    endif()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE DOT_PACK_BASE="${DOT_PACK_BASE}")
endif()
