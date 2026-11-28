# Port: PC simulator. The application, lib, LVGL and the layer compositor
# are the same sources as on the ESP32-S3; only the port and the simulated
# hardware (src/hw/sim) differ.
#
#   freertos_kernel   src/lib/FreeRTOS-Kernel (git submodule), POSIX port
#   pc_sim            this folder: entry, board, osal, time, host glue

# --- FreeRTOS kernel: POSIX port, heap_4, configuration from this folder ----
add_library(freertos_config INTERFACE)
target_include_directories(freertos_config SYSTEM INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
# FreeRTOSConfig.h includes port/assert.h.
target_link_libraries(freertos_config INTERFACE port_api)
set(FREERTOS_PORT GCC_POSIX CACHE STRING "FreeRTOS port" FORCE)
set(FREERTOS_HEAP 4 CACHE STRING "FreeRTOS heap" FORCE)
add_subdirectory(${CMAKE_SOURCE_DIR}/src/lib/FreeRTOS-Kernel
                 ${CMAKE_BINARY_DIR}/src/lib/FreeRTOS-Kernel EXCLUDE_FROM_ALL)
target_compile_options(freertos_kernel PRIVATE -w)
target_compile_options(freertos_kernel_port PRIVATE -w)

# --- The simulated hardware ----------------------------------------------
add_subdirectory(${CMAKE_SOURCE_DIR}/src/hw/sim ${CMAKE_BINARY_DIR}/src/hw/sim)

# --- The executable ---------------------------------------------------------
add_executable(${PROJECT_NAME}
    ${CMAKE_SOURCE_DIR}/src/main.c
    board.c
    sim_host.c
    hal_time_posix.c
    ${CMAKE_SOURCE_DIR}/src/port/common/osal_freertos.c
)
target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_SOURCE_DIR}/src/hw/sim)
# Link order: app and lib call into the port (osal, hal_time) and hw.
target_link_libraries(${PROJECT_NAME} PRIVATE
    application lib_core lvgl hw_sim hw_common panels port_api
    freertos_kernel freertos_config
    project_warnings
)
