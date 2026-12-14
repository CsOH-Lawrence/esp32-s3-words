idf_component_register(
    SRCS "settings_app.cpp" "settings_backend.cpp"
    INCLUDE_DIRS "."
    REQUIRES brookesia_core brookesia_app_words device_resources nvs_flash waveshare__esp32_s3_touch_amoled_2_16
    WHOLE_ARCHIVE
)
