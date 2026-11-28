# Unit tests: host only, Unity + CTest.
#
#   cmake --preset sim-debug
#   cmake --build --preset sim-debug
#   ctest --preset sim-debug
#
# One executable per test file. A test links only the module it tests;
# what that module needs from a port comes from support/stubs.c.

set(UNITY_DIR ${CMAKE_SOURCE_DIR}/src/lib/Unity)
if(NOT EXISTS ${UNITY_DIR}/src/unity.c)
    message(FATAL_ERROR "Unity is missing. Run: git submodule update --init src/lib/Unity")
endif()

add_library(unity STATIC ${UNITY_DIR}/src/unity.c)
target_include_directories(unity PUBLIC ${UNITY_DIR}/src)

# add_unit_test(<name> LIBS <libraries...> [STUBS])
#   test/test_<name>.c -> executable test_<name>, CTest test <name>
function(add_unit_test name)
    cmake_parse_arguments(ARG "STUBS" "" "LIBS" ${ARGN})
    set(sources test_${name}.c)
    if(ARG_STUBS)
        list(APPEND sources support/stubs.c)
    endif()
    add_executable(test_${name} ${sources})
    target_include_directories(test_${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_${name} PRIVATE ${ARG_LIBS} unity project_warnings)
    add_test(NAME ${name} COMMAND test_${name})
endfunction()

add_unit_test(status       LIBS port_api)
add_unit_test(can_timing   LIBS port_api)
add_unit_test(panel_desc   LIBS panels port_api)
add_unit_test(gfx          LIBS lib_core)
add_unit_test(damper       LIBS lib_core)
add_unit_test(ui_core      LIBS lib_core STUBS)
add_unit_test(can_decode   LIBS lib_core STUBS)
add_unit_test(can_log      LIBS lib_core)
add_unit_test(can_source   LIBS lib_core STUBS)
add_unit_test(vehicle_data LIBS lib_core STUBS)
add_unit_test(soft_display LIBS hw_common STUBS)
