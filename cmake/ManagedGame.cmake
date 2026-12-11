# Resolve the headers and nethost DLL from the installed x64 .NET SDK.
find_program(DOTNET_EXECUTABLE NAMES dotnet REQUIRED)
get_filename_component(DOTNET_ROOT "${DOTNET_EXECUTABLE}" DIRECTORY)
file(GLOB DOTNET_HOST_PACKS LIST_DIRECTORIES TRUE
    "${DOTNET_ROOT}/packs/Microsoft.NETCore.App.Host.win-x64/*")
list(SORT DOTNET_HOST_PACKS COMPARE NATURAL ORDER DESCENDING)
unset(DOTNET_HOST_NATIVE)
foreach(pack IN LISTS DOTNET_HOST_PACKS)
    set(native "${pack}/runtimes/win-x64/native")
    if(EXISTS "${native}/nethost.lib" AND EXISTS "${native}/nethost.dll"
       AND EXISTS "${native}/hostfxr.h"
       AND EXISTS "${native}/nethost.h" AND EXISTS "${native}/coreclr_delegates.h")
        set(DOTNET_HOST_NATIVE "${native}")
        break()
    endif()
endforeach()
if(NOT DOTNET_HOST_NATIVE)
    message(FATAL_ERROR "Install the x64 .NET 10 SDK or configure with -DHIRO_ENABLE_CSHARP=OFF.")
endif()

target_sources(${PROJECT_NAME} PRIVATE Engine/src/Scripting/ManagedGame.cpp)
target_include_directories(${PROJECT_NAME} PRIVATE "${DOTNET_HOST_NATIVE}")
target_compile_definitions(${PROJECT_NAME} PRIVATE HIRO_ENABLE_CSHARP)
target_link_libraries(${PROJECT_NAME} PRIVATE "${DOTNET_HOST_NATIVE}/nethost.lib")

set(managed_config "$<IF:$<CONFIG:Debug>,Debug,Release>")
set(managed_output "${CMAKE_CURRENT_BINARY_DIR}/managed/$<CONFIG>")
get_property(multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
set(runtime_output "${CMAKE_CURRENT_BINARY_DIR}/bin")
if(multi_config)
    string(APPEND runtime_output "/$<CONFIG>")
endif()
set(managed_runtime "${runtime_output}/Managed")
hiro_managed_sources("${CMAKE_CURRENT_SOURCE_DIR}" "${HIRO_GAME_ASSETS}" managed_inputs)
# A removed or renamed script must invalidate the .NET assembly as well.
set(managed_input_list "${CMAKE_CURRENT_BINARY_DIR}/managed-inputs.txt")
file(CONFIGURE OUTPUT "${managed_input_list}" CONTENT "${managed_inputs}\n")

add_custom_command(
    OUTPUT "${managed_runtime}/source.sha256" "${managed_runtime}/Hiro.Game.dll"
        "${managed_runtime}/Hiro.Game.deps.json" "${managed_runtime}/Hiro.Game.runtimeconfig.json"
        "${runtime_output}/nethost.dll"
    DEPENDS ${managed_inputs} "${managed_input_list}" "${DOTNET_HOST_NATIVE}/nethost.dll"
        "${CMAKE_CURRENT_LIST_FILE}" "${CMAKE_CURRENT_LIST_DIR}/StampManagedSource.cmake"
    COMMAND "${DOTNET_EXECUTABLE}" build "${CMAKE_CURRENT_SOURCE_DIR}/Game/Managed/Hiro.Game.csproj"
        --configuration "${managed_config}"
        "-p:HiroPlayerSource=${hiro_Player_cs}"
        "-p:HiroGoalSource=${hiro_Goal_cs}"
        "-p:HiroAssetsDirectory=${HIRO_GAME_ASSETS}"
        --artifacts-path "${CMAKE_CURRENT_BINARY_DIR}/dotnet/$<CONFIG>"
        --output "${managed_output}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${managed_runtime}"
    # Using the import library keeps the same nethost DLL compatible with Debug and Release.
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${DOTNET_HOST_NATIVE}/nethost.dll" "${runtime_output}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${managed_output}/Hiro.Game.dll"
        "${managed_output}/Hiro.Game.deps.json"
        "${managed_output}/Hiro.Game.runtimeconfig.json"
        "${managed_runtime}"
    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DASSETS=${HIRO_GAME_ASSETS}"
        "-DSTAMP=${managed_runtime}/source.sha256" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/StampManagedSource.cmake"
    VERBATIM
)
add_custom_target(HiroManagedGame DEPENDS "${managed_runtime}/source.sha256")
add_dependencies(${PROJECT_NAME} HiroManagedGame)

install(FILES "${DOTNET_HOST_NATIVE}/nethost.dll" DESTINATION .)
install(FILES
    "${managed_output}/Hiro.Game.dll"
    "${managed_output}/Hiro.Game.deps.json"
    "${managed_output}/Hiro.Game.runtimeconfig.json"
    "${managed_runtime}/source.sha256"
    DESTINATION Managed
)
