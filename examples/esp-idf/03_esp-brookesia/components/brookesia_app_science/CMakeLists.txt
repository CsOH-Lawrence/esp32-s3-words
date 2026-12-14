idf_component_register(SRCS "science_app.cpp" "science_store.cpp" "font_science_extra_28.c"
    INCLUDE_DIRS "." REQUIRES brookesia_core brookesia_app_words espressif__zlib WHOLE_ARCHIVE)
