# application (src/app): the application. (Target name "app" is taken by ESP-IDF.) Hardware independent: may depend on lib_core and
# port_api only. It must NOT link a port, a hw driver or a panel, and it
# must not include ESP-IDF, FreeRTOS or SDL headers (the include paths are
# not there, so such an include fails to compile).

# --- Background image ---------------------------------------------------------
# Generated at build time from a PNG by tools/img2c.py (Python 3, standard
# library only). Regenerated when the PNG, the format or the tool changes.
find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(APP_BG_IMAGE "${CMAKE_CURRENT_SOURCE_DIR}/assets/background.png" CACHE FILEPATH
    "PNG shown by the background display layer")
set(APP_BG_FORMAT "l8" CACHE STRING
    "Pixel format of the background image in Flash: l8 (1 byte/pixel) or rgb565 (2 bytes/pixel)")
set_property(CACHE APP_BG_FORMAT PROPERTY STRINGS l8 rgb565)

set(IMG2C        ${CMAKE_SOURCE_DIR}/tools/img2c.py)
set(BG_IMAGE_SRC ${CMAKE_CURRENT_BINARY_DIR}/generated/bg_image_${APP_BG_FORMAT}.c)
add_custom_command(
    OUTPUT  ${BG_IMAGE_SRC}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/generated
    COMMAND Python3::Interpreter ${IMG2C} ${APP_BG_IMAGE} -o ${BG_IMAGE_SRC}
            --format ${APP_BG_FORMAT} --name g_bg_image
    DEPENDS ${APP_BG_IMAGE} ${IMG2C}
    COMMENT "Converting background image (${APP_BG_FORMAT})"
    VERBATIM
)

# --- CAN log replayed from Flash (APP_CAN_SOURCE_REPLAY) ----------------------
# A candump log turned into a C table by tools/can_log2c.py. Always built;
# the linker drops it unless app_config.h selects the replay source.
set(APP_CAN_REPLAY_LOG "${CMAKE_CURRENT_SOURCE_DIR}/assets/demo_drive.log" CACHE FILEPATH
    "candump log played by the Flash replay CAN source")
set(APP_CAN_REPLAY_MAX_FRAMES 4000 CACHE STRING
    "Frames of APP_CAN_REPLAY_LOG kept in Flash (24 bytes each)")

set(CAN_LOG2C       ${CMAKE_SOURCE_DIR}/tools/can_log2c.py)
set(CAN_REPLAY_SRC  ${CMAKE_CURRENT_BINARY_DIR}/generated/can_replay_log.c)
add_custom_command(
    OUTPUT  ${CAN_REPLAY_SRC}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/generated
    COMMAND Python3::Interpreter ${CAN_LOG2C} ${APP_CAN_REPLAY_LOG} -o ${CAN_REPLAY_SRC}
            --max-frames ${APP_CAN_REPLAY_MAX_FRAMES}
    DEPENDS ${APP_CAN_REPLAY_LOG} ${CAN_LOG2C}
    COMMENT "Converting CAN replay log"
    VERBATIM
)

# --- Library ------------------------------------------------------------------
add_library(application STATIC
    app.c
    display_layers.c
    bringup/display_test.c
    bringup/layer_demo.c
    bringup/gauge_demo.c
    can_rx.c
    ui/cluster_screen.c
    vehicles/vehicle_demo.c
    vehicles/vehicle_fiat_egea.c
    ${BG_IMAGE_SRC}
    ${CAN_REPLAY_SRC}
)
target_include_directories(application PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(application PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(application PUBLIC lib_core port_api)
target_link_libraries(application PRIVATE project_warnings)

# What the UI task shows (app_config.h, APP_SCREEN_*); empty = app_config.h decides.
#   0 wiring test pattern, 1 two-layer demo, 2 LVGL gauge demo, 3 instrument cluster
set(APP_SCREEN "" CACHE STRING "Screen shown by the UI task (0..3, empty = app_config.h)")
if(NOT APP_SCREEN STREQUAL "")
    target_compile_definitions(application PRIVATE APP_SCREEN=${APP_SCREEN})
endif()
