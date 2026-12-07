# ========================================
# vhlibrle7b tests
#
# This file works both as a standalone project:
#   cmake -S tests -B tests/build
# and as a subdirectory of the top-level project:
#   cmake -S . -B build -DVHLIBRLE7B_BUILD_TESTS=ON
# ========================================

cmake_minimum_required(VERSION 3.16)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(vhlibrle7b-tests VERSION 0.2.0 LANGUAGES CXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Use the top-level interface target when available; otherwise create one for
# the standalone tests build.
if(TARGET vhlib_rle7b)
    set(VHLIBRLE7B_TEST_LIB vhlib_rle7b)
else()
    add_library(vhlib_rle7b_interface INTERFACE)
    target_include_directories(vhlib_rle7b_interface INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src)
    target_compile_features(vhlib_rle7b_interface INTERFACE cxx_std_17)
    set(VHLIBRLE7B_TEST_LIB vhlib_rle7b_interface)
endif()

set(VHLIBRLE7B_TEST_EXECUTABLES
    test_pack_bmode
    test_unpack_bmode
    test_pack_smode
    test_unpack_smode
    test_pack_dmode
    test_unpack_dmode
    test_dmode_edge
    test_smode_edge
    test_header_validation
    test_unpack_dmode_advanced
)

foreach(test_name IN LISTS VHLIBRLE7B_TEST_EXECUTABLES)
    add_executable(${test_name} ${test_name}.cpp)
    target_link_libraries(${test_name} PRIVATE ${VHLIBRLE7B_TEST_LIB})
endforeach()

# ========================================
# CTest integration
# ========================================
enable_testing()

add_test(NAME dmode_edge COMMAND test_dmode_edge)
add_test(NAME smode_edge COMMAND test_smode_edge)
add_test(NAME header_validation COMMAND test_header_validation)

find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(
        NAME all_modes
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_all.py
                --build-dir ${CMAKE_CURRENT_BINARY_DIR}
                --packed-dir ${CMAKE_CURRENT_BINARY_DIR}/packed
                --restored-dir ${CMAKE_CURRENT_BINARY_DIR}/restored
                --no-build
                --junit-xml ${CMAKE_CURRENT_BINARY_DIR}/test_all.xml
    )
    set_tests_properties(all_modes PROPERTIES TIMEOUT 600)
endif()

# ========================================
# Convenience targets
# ========================================
add_custom_target(run_tests
    COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    DEPENDS ${VHLIBRLE7B_TEST_EXECUTABLES}
    USES_TERMINAL
)

# Backward-compatible alias.
add_custom_target(run_all_tests DEPENDS run_tests)
