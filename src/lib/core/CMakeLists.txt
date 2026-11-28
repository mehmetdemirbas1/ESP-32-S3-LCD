# lib_core: hardware-independent modules shared by the application
# (log, gfx, ui_core, CAN decoding and software CAN sources, vehicle_data).
# May depend on port_api and on third-party libraries (LVGL) only.
add_library(lib_core STATIC
    log/log.c
    gfx/gfx.c
    ui_core/ui_core.c
    ui_core/ui_needle.c
    ui_core/damper.c
    can/can_decode.c
    can/can_log.c
    can/can_replay.c
    can/can_sim.c
    vehicle/vehicle_data.c
)
target_include_directories(lib_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(lib_core PUBLIC port_api lvgl)
target_link_libraries(lib_core PRIVATE project_warnings)
if(NOT ESP_PLATFORM)
    target_link_libraries(lib_core PRIVATE m) # ESP-IDF links libm itself
endif()
