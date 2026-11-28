# panels: panel descriptors, pure data, MCU-independent.
add_library(panels STATIC ht0700ei02a.c)
target_include_directories(panels PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(panels PUBLIC port_api)
target_link_libraries(panels PRIVATE project_warnings)
