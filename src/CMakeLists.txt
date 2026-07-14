cmake_minimum_required(VERSION 3.20)
project(d3d11_proxy LANGUAGES CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Must build as x64 (-A x64). The game is 64-bit.")
endif()

add_library(d3d11_proxy SHARED
    dllmain.cpp
    d3d11_proxy.def
)

target_precompile_headers(d3d11_proxy PRIVATE pch.h)
target_compile_features(d3d11_proxy PRIVATE cxx_std_17)

target_link_libraries(d3d11_proxy PRIVATE
    d3d11
    dxgi
    d2d1
    dwrite
)

set_target_properties(d3d11_proxy PROPERTIES
    OUTPUT_NAME "d3d11"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out"
)
