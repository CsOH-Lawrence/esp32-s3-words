get_filename_component(SCI_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(SCI_COMP "${SCI_ROOT}/examples/esp-idf/03_esp-brookesia/components/brookesia_app_science")
set(SCI_ZLIB "${SCI_ROOT}/examples/esp-idf/03_esp-brookesia/managed_components/espressif__zlib/zlib")
add_library(science_inflate STATIC "${SCI_ZLIB}/inflate.c" "${SCI_ZLIB}/inffast.c" "${SCI_ZLIB}/inftrees.c" "${SCI_ZLIB}/zutil.c" "${SCI_ZLIB}/adler32.c" "${SCI_ZLIB}/crc32.c")
target_include_directories(science_inflate PUBLIC "${SCI_ZLIB}")
add_executable(science_ui_preview "${SCI_ROOT}/desktop/science_preview.cpp" "${SCI_COMP}/science_app.cpp" "${SCI_COMP}/science_store.cpp" "${SCI_COMP}/font_science_extra_28.c"
    "${SCI_ROOT}/examples/esp-idf/03_esp-brookesia/components/brookesia_app_words/fonts/font_cn_28.c")
target_compile_definitions(science_ui_preview PRIVATE SCIENCE_DESKTOP_PREVIEW MATH_DESKTOP_PREVIEW)
target_include_directories(science_ui_preview PRIVATE "${SCI_COMP}" "${SCI_ROOT}/examples/esp-idf/03_esp-brookesia/components/brookesia_app_math")
target_link_libraries(science_ui_preview PRIVATE lvgl science_inflate)
# Explicit dependencies also work with localized MSVC include-trace prefixes.
set_source_files_properties("${SCI_COMP}/science_store.cpp" PROPERTIES OBJECT_DEPENDS "${SCI_COMP}/science_meta.inc;${SCI_COMP}/science_blob.inc;${SCI_COMP}/science_store.hpp")
set_source_files_properties("${SCI_COMP}/science_app.cpp" "${SCI_ROOT}/desktop/science_preview.cpp" PROPERTIES OBJECT_DEPENDS "${SCI_COMP}/science_app.hpp;${SCI_COMP}/science_store.hpp;${SCI_COMP}/cloud_bitmap.hpp;${SCI_COMP}/cloud_points.inc")
