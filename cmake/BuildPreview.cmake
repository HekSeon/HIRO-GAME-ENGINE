cmake_path(NORMAL_PATH SOURCE)
cmake_path(NORMAL_PATH OUTPUT)
file(MAKE_DIRECTORY "${OUTPUT}")
file(LOCK "${OUTPUT}/preview.lock" GUARD PROCESS TIMEOUT 30)
# Hash source inputs so a failed build can never be mistaken for a current preview.
file(GLOB_RECURSE inputs LIST_DIRECTORIES false
    "${SOURCE}/Engine/include/*" "${SOURCE}/Engine/modules/*" "${SOURCE}/cmake/*"
    "${SOURCE}/Game/Native/*" "${SOURCE}/SamplePlatformer/Assets/*.cpp" "${SOURCE}/SamplePlatformer/Assets/*.h")
if(CSHARP)
    file(GLOB_RECURSE managed_inputs LIST_DIRECTORIES false
        "${SOURCE}/Game/Managed/*.cs" "${SOURCE}/Game/Managed/*.csproj"
        "${SOURCE}/SamplePlatformer/Assets/*.cs")
    list(APPEND inputs ${managed_inputs})
endif()
list(FILTER inputs EXCLUDE REGEX "/(bin|obj)/")
list(APPEND inputs "${SOURCE}/CMakeLists.txt")
list(SORT inputs)
set(manifest "${CSHARP}|${VULKAN}")
foreach(input IN LISTS inputs)
    file(SHA256 "${input}" hash)
    string(APPEND manifest "\n${input}:${hash}")
endforeach()
string(SHA256 fingerprint "${manifest}")
set(stamp "${OUTPUT}/source.sha256")
set(artifacts_ready FALSE)
if(EXISTS "${OUTPUT}/bin/HiroNativePlayer.dll")
    if(NOT CSHARP OR (EXISTS "${OUTPUT}/bin/Managed/Hiro.Game.dll" AND
        EXISTS "${OUTPUT}/bin/Managed/source.sha256"))
        set(artifacts_ready TRUE)
    endif()
endif()
if(EXISTS "${stamp}" AND artifacts_ready)
    file(READ "${stamp}" previous)
    if(previous STREQUAL fingerprint)
        return()
    endif()
endif()

file(REMOVE "${stamp}")
set(log "${OUTPUT}/build.log")
execute_process(COMMAND "${SOURCE}/cmake/BuildPreviewWindows.cmd"
    "${CMAKE_COMMAND}" "${SOURCE}" "${OUTPUT}" "${CSHARP}" "${VULKAN}"
    OUTPUT_FILE "${log}" ERROR_FILE "${log}" RESULT_VARIABLE result)
if(NOT result STREQUAL "0")
    message(FATAL_ERROR "Preview build failed: ${log}")
endif()
file(WRITE "${stamp}" "${fingerprint}")
