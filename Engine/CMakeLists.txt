cmake_minimum_required(VERSION 3.20)

project(DX11Engine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

file(GLOB_RECURSE ENGINE_SOURCES
    src/*.cpp
    src/*.h
)

add_executable(DX11Engine ${ENGINE_SOURCES})

target_include_directories(DX11Engine PRIVATE src)

target_link_libraries(DX11Engine
    d3d11
    dxgi
    d3dcompiler
)
