# hw_common: hardware-independent driver building blocks shared by several
# boards (the software layer compositor). Host-testable.
add_library(hw_common STATIC soft_display.c)
target_include_directories(hw_common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(hw_common PUBLIC port_api)
target_link_libraries(hw_common PRIVATE project_warnings)
