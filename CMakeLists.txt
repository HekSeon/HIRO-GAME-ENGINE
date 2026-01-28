cmake_minimum_required(VERSION 3.20)

project(DX11Engine LANGUAGES CXX)

# ===============================
# C++ ayarları
# ===============================
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ===============================
# Kaynak dizinleri
# ===============================
set(ENGINE_ROOT ${CMAKE_CURRENT_SOURCE_DIR})

# ===============================
# C++ kaynakları
# ===============================
file(GLOB_RECURSE ENGINE_SOURCES CONFIGURE_DEPENDS
    ${ENGINE_ROOT}/Engine/src/*.cpp
    ${ENGINE_ROOT}/Engine/src/*.h
)

# ===============================
# Shader dosyaları (derlenmez)
# ===============================
file(GLOB_RECURSE ENGINE_SHADERS CONFIGURE_DEPENDS
    ${ENGINE_ROOT}/Engine/shaders/*.hlsl
)

# Shader'ları derleme dışı bırak
set_source_files_properties(${ENGINE_SHADERS}
    PROPERTIES
        HEADER_FILE_ONLY TRUE
)

# ===============================
# Executable
# ===============================
add_executable(DX11Engine WIN32
    ${ENGINE_SOURCES}
    ${ENGINE_SHADERS}
)

# ===============================
# Include dizinleri
# ===============================
target_include_directories(DX11Engine PRIVATE
    ${ENGINE_ROOT}/Engine/src
)

# ===============================
# Windows / DirectX kütüphaneleri
# ===============================
target_link_libraries(DX11Engine PRIVATE
    d3d11
    dxgi
    d3dcompiler
)

# ===============================
# Visual Studio klasör düzeni
# ===============================
source_group(
    TREE   ${ENGINE_ROOT}
    PREFIX ""
    FILES
        ${ENGINE_SOURCES}
        ${ENGINE_SHADERS}
)

# ===============================
# Output dizinleri
# ===============================
set_target_properties(DX11Engine PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${ENGINE_ROOT}/bin
)
