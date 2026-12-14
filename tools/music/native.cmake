get_filename_component(MUSIC_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(MUSIC_COMP "${MUSIC_ROOT}/examples/esp-idf/03_esp-brookesia/components")
add_executable(music_ui_preview "${MUSIC_ROOT}/desktop/music_preview.cpp"
    "${MUSIC_COMP}/brookesia_app_words/fonts/font_cn_28.c"
    "${MUSIC_COMP}/brookesia_app_science/font_science_extra_28.c")
target_compile_definitions(music_ui_preview PRIVATE MATH_DESKTOP_PREVIEW)
target_include_directories(music_ui_preview PRIVATE "${MUSIC_COMP}/brookesia_app_math")
target_link_libraries(music_ui_preview PRIVATE lvgl)
add_executable(music_stream_test "${MUSIC_ROOT}/tests/music_stream_test.cpp")
target_include_directories(music_stream_test PRIVATE "${MUSIC_COMP}/brookesia_app_words" "${MUSIC_COMP}/brookesia_app_words/third_party")
