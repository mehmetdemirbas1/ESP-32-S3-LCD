# hw_sim: the simulated hardware of the PC simulator, on SDL3.
#
#   SDL3     src/lib/SDL (git submodule), built from source, linked statically
#   hw_sim   display (soft_display + SDL window), console (stdout),
#            backlight, CAN (candump log replay)
#
# FreeRTOS calls go through port/osal.h; the critical sections around host
# library calls (sim_host_lock) come from the pc_sim port.

set(SDL_DIR ${CMAKE_SOURCE_DIR}/src/lib/SDL)
if(NOT EXISTS ${SDL_DIR}/CMakeLists.txt)
    message(FATAL_ERROR "SDL is missing. Run: git submodule update --init src/lib/SDL")
endif()

# Static library only: nothing to carry next to the executable.
set(SDL_SHARED       OFF CACHE BOOL "" FORCE)
set(SDL_STATIC       ON  CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS        OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES     OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL      OFF CACHE BOOL "" FORCE)
# Only what the simulator uses: video + render (window).
set(SDL_AUDIO    OFF CACHE BOOL "" FORCE)
set(SDL_CAMERA   OFF CACHE BOOL "" FORCE)
set(SDL_JOYSTICK OFF CACHE BOOL "" FORCE)
set(SDL_HAPTIC   OFF CACHE BOOL "" FORCE)
set(SDL_HIDAPI   OFF CACHE BOOL "" FORCE)
set(SDL_SENSOR   OFF CACHE BOOL "" FORCE)
set(SDL_POWER    OFF CACHE BOOL "" FORCE)
set(SDL_GPU      OFF CACHE BOOL "" FORCE)
set(SDL_DIALOG   OFF CACHE BOOL "" FORCE)
set(SDL_TRAY     OFF CACHE BOOL "" FORCE)
set(SDL_CAMERA   OFF CACHE BOOL "" FORCE)
add_subdirectory(${SDL_DIR} ${CMAKE_BINARY_DIR}/src/lib/SDL EXCLUDE_FROM_ALL)

add_library(hw_sim STATIC
    sim_display_sdl.c
    sim_serial_stdio.c
    sim_backlight.c
    sim_can_replay.c
)
target_include_directories(hw_sim PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(hw_sim
    PUBLIC  port_api
    PRIVATE hw_common SDL3::SDL3-static project_warnings
)
