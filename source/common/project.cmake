# Project setup shared by every variant. Included by each variant's
# CMakeLists.txt right before its project() call.

if(NOT DEFINED ENV{ESP_MATTER_PATH})
    message(FATAL_ERROR "Please set ESP_MATTER_PATH to the path of esp-matter repo")
endif()

# The version, from the same header as the firmware takes it from.
set(version_header "${CMAKE_CURRENT_LIST_DIR}/version.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${version_header}")
file(READ "${version_header}" version_text)
if(NOT version_text MATCHES "SOFTWARE_VERSION +(0x[0-9a-fA-F]+)")
    message(FATAL_ERROR "No version number in ${version_header}")
endif()
math(EXPR PROJECT_VER_NUMBER "${CMAKE_MATCH_1}")
if(NOT version_text MATCHES "SOFTWARE_VERSION_STRING +\"(([0-9]+)\\.([0-9]+)\\.([0-9]+))\"")
    message(FATAL_ERROR "No version string of the form X.Y.Z in ${version_header}")
endif()
set(PROJECT_VER "${CMAKE_MATCH_1}")
math(EXPR expected_number "(${CMAKE_MATCH_2} << 16) | (${CMAKE_MATCH_3} << 8) | ${CMAKE_MATCH_4}")
if(NOT PROJECT_VER_NUMBER EQUAL expected_number)
    message(FATAL_ERROR "The version string and number in ${version_header} do not agree")
endif()

# Every Shelly Gen4 device has an ESP32-C6. Setting the target here means a
# plain `idf.py build` works, without `idf.py set-target` first.
if(IDF_TARGET AND NOT IDF_TARGET STREQUAL "esp32c6")
    message(FATAL_ERROR "This firmware only supports the esp32c6 target, not ${IDF_TARGET}")
endif()
set(IDF_TARGET "esp32c6")

if(NOT DEFINED ENV{ESP_MATTER_DEVICE_PATH})
    set(ENV{ESP_MATTER_DEVICE_PATH} $ENV{ESP_MATTER_PATH}/device_hal/device/esp32c6_devkit_c)
endif()

set(ESP_MATTER_PATH $ENV{ESP_MATTER_PATH})
set(MATTER_SDK_PATH ${ESP_MATTER_PATH}/connectedhomeip/connectedhomeip)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
include(${ESP_MATTER_PATH}/examples/common/cmake_common/components_include.cmake)
include($ENV{ESP_MATTER_DEVICE_PATH}/esp_matter_device.cmake)

set(EXTRA_COMPONENT_DIRS
    "${ESP_MATTER_PATH}/examples/common"
    "${MATTER_SDK_PATH}/config/esp32/components"
    "${ESP_MATTER_PATH}/components"
    "${ESP_MATTER_PATH}/device_hal/device"
    ${extra_components_dirs_append})

# The shared settings first, then the variant's own on top. Set after
# components_include.cmake, which overwrites this variable.
set(SDKCONFIG_DEFAULTS
    "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults"
    "${CMAKE_SOURCE_DIR}/sdkconfig.defaults")

# ESP-IDF only reads the defaults when it creates sdkconfig. Without this, a
# variant that was configured before keeps its old settings unnoticed, which
# include safety settings such as the task watchdog.
foreach(defaults ${SDKCONFIG_DEFAULTS})
    if(EXISTS "${CMAKE_SOURCE_DIR}/sdkconfig" AND "${defaults}" IS_NEWER_THAN "${CMAKE_SOURCE_DIR}/sdkconfig")
        message(WARNING "${defaults} has changed since this variant was configured. "
                        "Run `idf.py set-target esp32c6` to apply it.")
    endif()
endforeach()

# One set of component versions for every variant.
idf_build_set_property(DEPENDENCIES_LOCK "${CMAKE_CURRENT_LIST_DIR}/dependencies.lock")
