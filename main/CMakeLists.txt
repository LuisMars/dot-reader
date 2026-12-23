idf_component_register(SRCS "app_main.c" "ui.c" "reader_fonts.c" "library.c" "page.cpp" "net.c" "HtmlArticleExtractor.cpp"
    INCLUDE_DIRS "."
    PRIV_REQUIRES kode kscreen esp_http_client mbedtls esp_timer nvs_flash)
