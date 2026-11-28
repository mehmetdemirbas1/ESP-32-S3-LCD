# port_api: the interfaces between the layers (board, hal_*, osal, panel
# description, status codes) plus tiny hardware-independent helpers.
# Must never include or link anything MCU- or OS-specific.
add_library(port_api STATIC status.c assert.c can_timing.c)
target_include_directories(port_api PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(port_api PRIVATE project_warnings)
