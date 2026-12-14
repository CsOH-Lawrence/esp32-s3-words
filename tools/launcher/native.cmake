set(LAUNCHER_ROOT "${CMAKE_CURRENT_LIST_DIR}/../..")
set(LAUNCHER_CORE "${LAUNCHER_ROOT}/examples/esp-idf/03_esp-brookesia/components/brookesia_core")
add_executable(launcher_ui_preview
    "${LAUNCHER_ROOT}/desktop/launcher_preview.cpp"
    "${LAUNCHER_CORE}/systems/phone/widgets/app_launcher/esp_brookesia_app_launcher.cpp"
    "${LAUNCHER_CORE}/systems/phone/widgets/app_launcher/esp_brookesia_app_launcher_icon.cpp"
    "${LAUNCHER_CORE}/systems/base/assets/fonts/maison_neue_book/esp_brookesia_font_maison_neue_book_20.c")
target_compile_features(launcher_ui_preview PRIVATE cxx_std_20)
target_include_directories(launcher_ui_preview PRIVATE
    "${LAUNCHER_ROOT}/desktop/launcher_stubs" "${LAUNCHER_CORE}" "${LAUNCHER_CORE}/gui"
    "${LAUNCHER_ROOT}/examples/esp-idf/03_esp-brookesia/managed_components/lvgl__lvgl/src")
target_link_libraries(launcher_ui_preview PRIVATE lvgl)
set_property(SOURCE "${LAUNCHER_ROOT}/desktop/launcher_preview.cpp" APPEND PROPERTY OBJECT_DEPENDS
    "${LAUNCHER_CORE}/systems/phone/stylesheets/480_480/dark/app_launcher_data.hpp")
