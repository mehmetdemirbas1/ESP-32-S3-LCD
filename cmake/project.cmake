# Common build setup of the project, used by both builds:
#   - the ESP32-S3 build: from the board component inside ESP-IDF
#     (src/port/esp32s3_n16r8/CMakeLists.txt)
#   - the PC simulator build: from the root CMakeLists.txt
#
# Layers (dependencies point downwards only):
#
#   application  ->  lib_core -> lvgl  ->  port_api  <-  hw_common, panels, hw_<board>, port/<board>
#
# app and lib never link a port or a hw driver, so an MCU / OS header
# included from those folders fails to compile.

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

# Extra warnings for our own code only (submodules under src/lib are built
# without them).
if(NOT TARGET project_warnings)
    add_library(project_warnings INTERFACE)
    target_compile_options(project_warnings INTERFACE
        -Wall -Wextra -Wshadow -Wdouble-promotion -Wformat=2 -Wmissing-prototypes
    )
    if(PROJECT_WERROR)
        target_compile_options(project_warnings INTERFACE -Werror)
    endif()
endif()

# The hardware-independent libraries, in dependency order.
macro(project_add_common_libraries)
    add_subdirectory(${CMAKE_SOURCE_DIR}/src/port/api   ${CMAKE_BINARY_DIR}/src/port/api)
    add_subdirectory(${CMAKE_SOURCE_DIR}/src/hw/panels  ${CMAKE_BINARY_DIR}/src/hw/panels)
    add_subdirectory(${CMAKE_SOURCE_DIR}/src/hw/common  ${CMAKE_BINARY_DIR}/src/hw/common)
    add_subdirectory(${CMAKE_SOURCE_DIR}/src/lib/lvgl_conf ${CMAKE_BINARY_DIR}/src/lib/lvgl_conf)
    add_subdirectory(${CMAKE_SOURCE_DIR}/src/lib/core  ${CMAKE_BINARY_DIR}/src/lib/core)
    add_subdirectory(${CMAKE_SOURCE_DIR}/src/app       ${CMAKE_BINARY_DIR}/src/app)
endmacro()
