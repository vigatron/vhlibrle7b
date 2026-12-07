cmake_minimum_required(VERSION 3.16)

# Project with B-Mode, S-Mode and D-Mode support (v0.2.0)
project(vhlibrle7b VERSION 0.2.0 LANGUAGES CXX)

if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    set(VHLIBRLE7B_TESTS_DEFAULT ON)
else()
    set(VHLIBRLE7B_TESTS_DEFAULT OFF)
endif()
option(VHLIBRLE7B_BUILD_TESTS "Build vhlibrle7b tests" ${VHLIBRLE7B_TESTS_DEFAULT})

#
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/version.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/version_vhlibrle7b.h"
)

#
add_library(vhlib_rle7b INTERFACE)

#
target_compile_features(vhlib_rle7b INTERFACE cxx_std_17)

#
target_sources(vhlib_rle7b INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/vhlibrle7binc.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/vhlibrle7berrs.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/vhlibrle7bcrc.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/vhlibrle7bmreg.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/vhlibrle7bmem.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/vhlibrle7bstrm.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/vhlibrle7b.hpp
)

#
target_include_directories(vhlib_rle7b INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
)

if(VHLIBRLE7B_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

