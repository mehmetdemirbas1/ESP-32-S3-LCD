cmake_minimum_required(VERSION 3.22)

# Which port to build: a folder name under src/port/. Chosen by the CMake
# preset (CMakePresets.json) or on the command line:
#   esp32s3_n16r8   the target board (ESP-IDF, needs ". ~/esp/esp-idf/export.sh")
#   pc_sim          PC simulator and unit tests (host GCC, SDL3, FreeRTOS POSIX port)
set(PORT "esp32s3_n16r8" CACHE STRING "Target port (folder under src/port)")
set_property(CACHE PORT PROPERTY STRINGS esp32s3_n16r8 pc_sim)
option(PROJECT_WERROR "Treat warnings in our own code as errors" OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(PORT STREQUAL "pc_sim")
    project(esp32s3_lcd_sim LANGUAGES C)
    message(STATUS "Port: ${PORT}, build type: ${CMAKE_BUILD_TYPE}")
    include(cmake/project.cmake)
    project_add_common_libraries()
    add_subdirectory(src/port/pc_sim)

    # Unit tests run on the host only (ctest --preset sim-debug).
    enable_testing()
    add_subdirectory(test)
else()
    # --- ESP-IDF project -------------------------------------------------------
    if(NOT DEFINED ENV{IDF_PATH})
        message(FATAL_ERROR "IDF_PATH is not set. Load ESP-IDF first: . ~/esp/esp-idf/export.sh")
    endif()
    set(PORT_DIR ${CMAKE_CURRENT_LIST_DIR}/src/port/${PORT})
    if(NOT EXISTS ${PORT_DIR}/CMakeLists.txt)
        message(FATAL_ERROR "Unknown port '${PORT}' (no ${PORT_DIR})")
    endif()

    # Board settings: sdkconfig.defaults of the port, plus sdkconfig.release
    # for the release build. The CMake presets pass SDKCONFIG_DEFAULTS and
    # SDKCONFIG (that is also what the VS Code ESP-IDF extension reads and
    # passes on); without them BUILD_VARIANT decides.
    set(BUILD_VARIANT "debug" CACHE STRING "debug or release (sdkconfig.release of the port)")
    if(NOT SDKCONFIG_DEFAULTS)
        set(SDKCONFIG_DEFAULTS ${PORT_DIR}/sdkconfig.defaults)
        if(BUILD_VARIANT STREQUAL "release" AND EXISTS ${PORT_DIR}/sdkconfig.release)
            list(APPEND SDKCONFIG_DEFAULTS ${PORT_DIR}/sdkconfig.release)
        endif()
    endif()
    # The generated sdkconfig stays in the build folder, not in the source tree.
    if(NOT SDKCONFIG)
        set(SDKCONFIG ${CMAKE_BINARY_DIR}/sdkconfig)
    endif()

    # Our only ESP-IDF component is the board port; it builds the rest of the
    # project (cmake/project.cmake). COMPONENTS limits the build to it and
    # the ESP-IDF components it needs.
    set(EXTRA_COMPONENT_DIRS ${PORT_DIR})
    set(COMPONENTS ${PORT})

    include($ENV{IDF_PATH}/tools/cmake/project.cmake)
    project(esp32s3_lcd)
endif()
