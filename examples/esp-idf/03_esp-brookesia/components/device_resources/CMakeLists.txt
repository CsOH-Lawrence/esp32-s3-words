idf_component_register(SRCS "device_resources.cpp" "fonts/font_cn_28_sd.c" "fonts/font_cn_32_sd.c"
    INCLUDE_DIRS "." REQUIRES lvgl waveshare__esp32_s3_touch_amoled_2_16 fatfs sdmmc espressif__zlib)
if(DEVICE_PROVISIONING)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE DEVICE_PROVISIONING=1)
endif()
