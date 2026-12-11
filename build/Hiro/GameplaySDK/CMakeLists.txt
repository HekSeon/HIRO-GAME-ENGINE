cmake_minimum_required(VERSION 3.20)
set(CMAKE_SYSTEM_VERSION "10.0.26100.0" CACHE STRING "Windows SDK version")
project(HIROEngine VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

option(HIRO_ENABLE_CSHARP "Build and load the C# gameplay assembly" ON)
option(HIRO_ENABLE_VULKAN "Build the Vulkan renderer" OFF)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS "Engine/src/*.cpp")
file(GLOB_RECURSE NATIVE_GAME_SOURCES CONFIGURE_DEPENDS "Game/Native/*.cpp")
file(GLOB_RECURSE HEADERS CONFIGURE_DEPENDS
    "Engine/src/*.h" "Engine/src/*.hpp" "Engine/include/*.h" "Game/Native/*.h" "Game/Native/*.hpp")
file(GLOB_RECURSE SHADERS CONFIGURE_DEPENDS "Engine/shaders/*.hlsl")

# Show HLSL in the IDE without asking MSBuild to compile it.
set_source_files_properties(${SHADERS} PROPERTIES HEADER_FILE_ONLY TRUE)
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${SOURCES} ${HEADERS} ${SHADERS})
list(REMOVE_ITEM SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/Engine/src/Scripting/ManagedGame.cpp")
if(NOT HIRO_ENABLE_VULKAN)
    list(REMOVE_ITEM SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/Engine/src/Renderer/VulkanRenderer.cpp")
endif()

# Embed the shared HLSL so editor and standalone launches work from any directory.
set(BASIC_VS "${CMAKE_CURRENT_SOURCE_DIR}/Engine/shaders/basic_vs.hlsl")
set(BASIC_PS "${CMAKE_CURRENT_SOURCE_DIR}/Engine/shaders/basic_ps.hlsl")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${BASIC_VS}" "${BASIC_PS}")
file(READ "${BASIC_VS}" HIRO_BASIC_VS)
file(READ "${BASIC_PS}" HIRO_BASIC_PS)
configure_file(cmake/BasicShaderSource.h.in generated/BasicShaderSource.h @ONLY)

add_executable(${PROJECT_NAME} WIN32 ${SOURCES} ${HEADERS} ${SHADERS})
set(HIRO_GAME_ASSETS "${CMAKE_CURRENT_SOURCE_DIR}/SamplePlatformer/Assets" CACHE PATH "Gameplay Assets directory")
include(cmake/GameplaySources.cmake)
hiro_gameplay_sources("${CMAKE_CURRENT_SOURCE_DIR}" "${HIRO_GAME_ASSETS}")
hiro_native_sources("${CMAKE_CURRENT_SOURCE_DIR}" "${HIRO_GAME_ASSETS}" native_assets)
set(native_player
    Engine/modules/NativePlayerExports.cpp ${NATIVE_GAME_SOURCES}
    ${native_assets})
add_library(HiroNativePlayer MODULE ${native_player})
target_include_directories(HiroNativePlayer PRIVATE Engine/include Game/Native "${HIRO_GAME_ASSETS}" SamplePlatformer/Assets)
add_dependencies(${PROJECT_NAME} HiroNativePlayer)
source_group("Gameplay" FILES ${native_player})
add_library(HiroGameplay INTERFACE)
target_include_directories(HiroGameplay INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/Engine/include")
target_link_libraries(${PROJECT_NAME} PRIVATE HiroGameplay)
target_include_directories(${PROJECT_NAME} PRIVATE
    Engine/src Game/Native SamplePlatformer/Assets "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_compile_definitions(${PROJECT_NAME} PRIVATE
    UNICODE _UNICODE $<$<CONFIG:Debug>:_DEBUG>
    HIRO_SOURCE_DIR=L"${CMAKE_CURRENT_SOURCE_DIR}"
    HIRO_CMAKE_EXE=L"${CMAKE_COMMAND}"
    HIRO_VERSION=L"${PROJECT_VERSION}")

# Both Direct3D backends use DXGI for their swap chains.
target_link_libraries(${PROJECT_NAME} PRIVATE d3d11 d3d12 dxgi d3dcompiler opengl32 shell32 comctl32 comdlg32 dwmapi)
if(HIRO_ENABLE_VULKAN)
    find_package(Vulkan REQUIRED)
    find_program(HIRO_GLSLC NAMES glslc HINTS "$ENV{VULKAN_SDK}/Bin" REQUIRED)
    foreach(stage IN ITEMS vert frag)
        set(shader "${CMAKE_CURRENT_SOURCE_DIR}/Engine/shaders/preview.${stage}")
        set(spirv "${CMAKE_CURRENT_BINARY_DIR}/generated/preview.${stage}.inc")
        add_custom_command(OUTPUT "${spirv}"
            COMMAND "${HIRO_GLSLC}" --target-env=vulkan1.0 -mfmt=c "${shader}" -o "${spirv}"
            DEPENDS "${shader}" VERBATIM)
        target_sources(${PROJECT_NAME} PRIVATE "${spirv}")
    endforeach()
    target_compile_definitions(${PROJECT_NAME} PRIVATE HIRO_ENABLE_VULKAN VK_USE_PLATFORM_WIN32_KHR)
    target_link_libraries(${PROJECT_NAME} PRIVATE Vulkan::Vulkan)
endif()

set_target_properties(${PROJECT_NAME} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/bin"
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_target_properties(HiroNativePlayer PROPERTIES LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/bin")

install(TARGETS ${PROJECT_NAME} HiroNativePlayer RUNTIME DESTINATION . LIBRARY DESTINATION .)
install(PROGRAMS "$<TARGET_FILE:${PROJECT_NAME}>" DESTINATION . RENAME HiroSample.exe)
install(DIRECTORY Engine/include/ DESTINATION include)
install(FILES LICENSE README.md DESTINATION .)
install(FILES design/hiro-editor.png DESTINATION design)
install(FILES SamplePlatformer/MixedPlatformer.hiro DESTINATION Projects/SamplePlatformer RENAME Sample.hero)
# Keep the example self-contained without packaging unrelated local Assets.
set(sample_assets
    SamplePlatformer/Assets/Player.cpp SamplePlatformer/Assets/Player.h SamplePlatformer/Assets/Player.cs
    SamplePlatformer/Assets/Goal.cpp SamplePlatformer/Assets/Goal.h SamplePlatformer/Assets/Goal.cs
    SamplePlatformer/Assets/GrovePlayer.cpp SamplePlatformer/Assets/GroveCheckpoint.cs)
install(FILES ${sample_assets} DESTINATION Projects/SamplePlatformer/Assets)
install(DIRECTORY SamplePlatformer/Assets/Textures DESTINATION Projects/SamplePlatformer/Assets)
# Installed editors use this build tree to rebuild gameplay without the original checkout.
install(FILES CMakeLists.txt DESTINATION GameplaySDK)
install(DIRECTORY Engine cmake Game DESTINATION GameplaySDK
    PATTERN "bin" EXCLUDE PATTERN "obj" EXCLUDE PATTERN "*.hiro" EXCLUDE)
install(FILES ${sample_assets} DESTINATION GameplaySDK/SamplePlatformer/Assets)

include(CTest)
if(HIRO_ENABLE_CSHARP)
    if(NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
        message(FATAL_ERROR "C# hosting requires an x64 build. Use -DHIRO_ENABLE_CSHARP=OFF for other architectures.")
    endif()
    include(cmake/ManagedGame.cmake)
endif()

if(BUILD_TESTING)
    set(sample_project "${CMAKE_CURRENT_SOURCE_DIR}/SamplePlatformer/MixedPlatformer.hiro")
    add_test(NAME GameplaySmoke COMMAND ${PROJECT_NAME} --script-smoke-test
        --project "${sample_project}")
    set(render_backends dx11 dx12 opengl)
    if(HIRO_ENABLE_VULKAN)
        list(APPEND render_backends vulkan)
    endif()
    foreach(backend IN LISTS render_backends)
        # Exercise both swap chain paths with the same scene and backend.
        add_test(NAME RenderGame.${backend} COMMAND ${PROJECT_NAME}
            --render-smoke-test --${backend} --project "${sample_project}")
        add_test(NAME RenderEditor.${backend} COMMAND ${PROJECT_NAME}
            --editor --render-smoke-test --${backend} --project "${sample_project}")
        set_tests_properties(RenderGame.${backend} RenderEditor.${backend}
            PROPERTIES LABELS graphics TIMEOUT 30 RESOURCE_LOCK hiro_graphics)
    endforeach()
endif()
