cmake_minimum_required(VERSION 3.16)
project(region_alloc LANGUAGES CXX)

# The harness passes RA_INCLUDE_DIR; the fallback is for your own local builds
if(NOT DEFINED RA_INCLUDE_DIR)
    set(RA_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/arenix/include")
endif()

add_library(region_alloc STATIC src/allocator.cpp)

target_include_directories(region_alloc PRIVATE
    ${RA_INCLUDE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_features(region_alloc PRIVATE cxx_std_17)
target_compile_options(region_alloc PRIVATE -Wall -Wextra)