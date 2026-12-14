get_filename_component(SETTINGS_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(SETTINGS_COMP "${SETTINGS_ROOT}/examples/esp-idf/03_esp-brookesia/components/brookesia_app_settings")
add_executable(settings_ui_preview "${SETTINGS_ROOT}/desktop/settings_preview.cpp" "${SETTINGS_ROOT}/desktop/settings_backend_mock.cpp" "${SETTINGS_COMP}/settings_app.cpp"
    "${SETTINGS_ROOT}/examples/esp-idf/03_esp-brookesia/components/brookesia_app_words/fonts/font_cn_24.c"
    "${SETTINGS_ROOT}/examples/esp-idf/03_esp-brookesia/components/brookesia_app_words/fonts/font_cn_28.c")
target_compile_definitions(settings_ui_preview PRIVATE SETTINGS_DESKTOP_PREVIEW MATH_DESKTOP_PREVIEW)
target_include_directories(settings_ui_preview PRIVATE "${SETTINGS_COMP}" "${SETTINGS_ROOT}/examples/esp-idf/03_esp-brookesia/components/brookesia_app_math")
target_link_libraries(settings_ui_preview PRIVATE lvgl)
set_source_files_properties("${SETTINGS_COMP}/settings_app.cpp" "${SETTINGS_ROOT}/desktop/settings_preview.cpp" "${SETTINGS_ROOT}/desktop/settings_backend_mock.cpp" PROPERTIES OBJECT_DEPENDS "${SETTINGS_COMP}/settings_app.hpp;${SETTINGS_COMP}/settings_backend.hpp")
