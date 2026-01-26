cmake_minimum_required(VERSION 3.26)

project(DX11Engine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src")
    message(FATAL_ERROR "src directory not found. Wrong CMake root.")
endif()

set(ENGINE_SOURCES
    src/main.cpp
    # diğer cpp dosyaları buraya
)

add_executable(DX11Engine ${ENGINE_SOURCES})

target_include_directories(DX11Engine PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(DX11Engine
    d3d11
    dxgi
    d3dcompiler
)
