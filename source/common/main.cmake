# The main component of every variant: the shared code in common/src, plus the
# files in the variant's own main/ directory. Included as the last line of each
# variant's main/CMakeLists.txt.
#
# Set EXTRA_COMMON_DIRS first to add other directories of common/, such as
# contact_sensor.

set(common_dirs "${CMAKE_CURRENT_LIST_DIR}/src")
foreach(dir ${EXTRA_COMMON_DIRS})
    list(APPEND common_dirs "${CMAKE_CURRENT_LIST_DIR}/${dir}")
endforeach()

# COMPONENT_DIR is the variant's main/, and two levels up is the device's
# directory with board.h. Keep these paths absolute: ESP-IDF takes relative
# include directories as relative to this file.
idf_component_register(SRC_DIRS          "${COMPONENT_DIR}" ${common_dirs}
                       PRIV_INCLUDE_DIRS "${COMPONENT_DIR}" "${COMPONENT_DIR}/../.." ${common_dirs}
                                         "${ESP_MATTER_PATH}/examples/common/utils"
                       KCONFIG_PROJBUILD "${CMAKE_CURRENT_LIST_DIR}/Kconfig.projbuild")

target_compile_options(${COMPONENT_LIB} PRIVATE "-DCHIP_HAVE_CONFIG_H")
