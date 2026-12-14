# For more information about build system see
# https://docs.espressif.com/projects/esp-idf/en/latest/api-guides/build-system.html
# The following five lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.5)
# Keep the offline science apps in the firmware when reconfiguring older builds.
option(DEVICE_PROVISIONING "Install SD resource files, then wait for final firmware" OFF)
if(DEVICE_PROVISIONING)
    set(EXCLUDE_COMPONENTS brookesia_app_settings)
endif()
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/components/brookesia_app_science" "${CMAKE_CURRENT_LIST_DIR}/components/device_resources")
if(NOT DEVICE_PROVISIONING)
    list(APPEND EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/components/brookesia_app_settings")
endif()
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

add_compile_options(
    "$<$<AND:$<COMPILE_LANG_AND_ID:CXX,GNU>,$<VERSION_GREATER_EQUAL:$<CXX_COMPILER_VERSION>,15.0>>:-Wno-error=deprecated-variadic-comma-omission>"
)

project(phone_s3_words_demo)
