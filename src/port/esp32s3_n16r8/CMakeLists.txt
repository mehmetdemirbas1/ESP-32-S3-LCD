# Port: ESP32-S3-WROOM-1 N16R8 with the HT0700EI02A panel.
#
# The only ESP-IDF component of the project. It holds the board code
# (entry, board_t, pins, osal, time) and builds the rest of the project as
# plain CMake libraries (cmake/project.cmake, src/hw/esp32s3). Those are
# added after idf_component_register(), so they get ESP-IDF's compiler
# flags, definitions and the sdkconfig include path from this directory.
idf_component_register(
    SRCS
        app_main.c
        ../../main.c
        board.c
        hal_time_esp.c
        ../common/osal_freertos.c
    INCLUDE_DIRS .
    REQUIRES
        esp_lcd esp_driver_twai esp_driver_gpio esp_timer esp_psram heap freertos log
        esp_system esp_rom esp_hw_support esp_common
)

# ESP-IDF first reads every component's CMakeLists.txt in script mode to
# collect requirements; only the real pass may create targets.
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    include(${CMAKE_SOURCE_DIR}/cmake/project.cmake)
    project_add_common_libraries()
    add_subdirectory(${CMAKE_SOURCE_DIR}/src/hw/esp32s3 ${CMAKE_BINARY_DIR}/src/hw/esp32s3)

    target_link_libraries(${COMPONENT_LIB} PRIVATE
        application lib_core lvgl hw_esp32s3 hw_common panels port_api project_warnings
    )
    # The interfaces in port_api (osal, hal_time, board_fatal) are implemented
    # here: every library that uses them must find this one after it on the
    # link line (a dependency cycle between static libraries, which CMake
    # resolves by repeating them).
    target_link_libraries(port_api INTERFACE ${COMPONENT_LIB})
endif()
