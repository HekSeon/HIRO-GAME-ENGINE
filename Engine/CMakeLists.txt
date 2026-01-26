cmake_minimum_required(VERSION 3.26)

project(DX11Engine LANGUAGES CXX)

# =========================
# C++ ayarları
# =========================
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# =========================
# Fail-fast: yanlış kökten açılma
# =========================
if (NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src")
    message(FATAL_ERROR "src directory not found. Wrong CMake root.")
endif()

# =========================
# Kaynaklar
# =========================
file(GLOB_RECURSE ENGINE_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.h
)

# =========================
# Executable (WINDOWS => wWinMain)
# =========================
add_executable(DX11Engine WIN32 ${ENGINE_SOURCES})

# =========================
# Include path
# =========================
target_include_directories(DX11Engine PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# =========================
# Visual Studio: disk ağacıyla birebir
# =========================
source_group(
    TREE   ${CMAKE_CURRENT_SOURCE_DIR}/src
    PREFIX ""
    FILES  ${ENGINE_SOURCES}
)

# =========================
# Windows + Unicode (ZORUNLU)
# =========================
target_compile_definitions(DX11Engine PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

# =========================
# DX11 linkleri
# =========================
target_link_libraries(DX11Engine PRIVATE
    d3d11
    dxgi
    d3dcompiler
)

# =========================
# MSVC ayarları
# =========================
if (MSVC)
    target_compile_options(DX11Engine PRIVATE /W4 /permissive-)
endif()
