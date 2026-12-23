# The main component of every variant. Included as the last line of each
# variant's main/CMakeLists.txt, which first sets COMMON_DIRS to the directories
# of common/ it needs besides src: its directory in variants/, and
# contact_sensor if it has one.

set(common_dirs "")
foreach(dir src ${COMMON_DIRS})
    list(APPEND common_dirs "${CMAKE_CURRENT_LIST_DIR}/${dir}")
endforeach()

# Two levels up from main/ is the device's directory with board.h. Keep the
# include directories absolute: ESP-IDF takes relative ones as relative to this
# file.
idf_component_register(SRC_DIRS          ${common_dirs}
                       PRIV_INCLUDE_DIRS "${COMPONENT_DIR}" "${COMPONENT_DIR}/../.." ${common_dirs}
                                         "${ESP_MATTER_PATH}/examples/common/utils"
                       KCONFIG_PROJBUILD "${CMAKE_CURRENT_LIST_DIR}/Kconfig.projbuild")

target_compile_options(${COMPONENT_LIB} PRIVATE "-DCHIP_HAVE_CONFIG_H")
