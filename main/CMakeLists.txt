idf_component_register(SRCS "app_main.c" "ui.c" "picture.c" "reader_fonts.c" "library.c" "page.cpp" "net.c" "HtmlArticleExtractor.cpp"
    INCLUDE_DIRS "."
    PRIV_REQUIRES dot_keyboard kode kscreen esp_http_client mbedtls esp_timer nvs_flash)
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    include("${CMAKE_CURRENT_LIST_DIR}/../tools/wuffs.cmake")
    target_include_directories(${COMPONENT_LIB} PRIVATE "${WUFFS_DIR}")
    set_source_files_properties(picture.c PROPERTIES COMPILE_OPTIONS "-Os")
endif()
