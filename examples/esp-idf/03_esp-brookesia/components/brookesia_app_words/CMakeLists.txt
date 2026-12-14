idf_component_register(
    SRCS
        "words_app.cpp"
        "music_app.cpp"
        "vocab_data.cpp"
        "vocab_store.cpp"
        "vocab_net.cpp"
        "vocab_audio.cpp"
        "vocab_lv_mem.c"
        "fonts/font_cn_24.c"
    INCLUDE_DIRS "."
    PRIV_INCLUDE_DIRS "third_party"
    EMBED_FILES "data/wordbank.vwb.gz"
    REQUIRES
        brookesia_core
        device_resources
        brookesia_app_blocks
        waveshare__esp32_s3_touch_amoled_2_16
        esp_http_client
        esp-tls
        esp_wifi
        nvs_flash
        json
        espressif__zlib
        mbedtls
        spi_flash
        esp_timer
        esp_driver_i2s
        esp_driver_gpio
    WHOLE_ARCHIVE
)
