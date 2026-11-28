# Use the open project's script sources when present, otherwise use the bundled defaults.
function(hiro_gameplay_sources source assets)
    foreach(name Player.cpp Player.h Goal.cpp Goal.h Player.cs Goal.cs)
        set(path "${assets}/${name}")
        if(NOT EXISTS "${path}" OR IS_DIRECTORY "${path}")
            set(path "${source}/SamplePlatformer/Assets/${name}")
        endif()
        string(REPLACE "." "_" key "${name}")
        set("hiro_${key}" "${path}" PARENT_SCOPE)
    endforeach()
endfunction()

function(hiro_native_sources source assets output)
    hiro_gameplay_sources("${source}" "${assets}")
    # Generated build systems can detect new translation units between CMake runs.
    if(NOT CMAKE_SCRIPT_MODE_FILE)
        set(configure_dependency CONFIGURE_DEPENDS)
    endif()
    file(GLOB_RECURSE scripts LIST_DIRECTORIES false ${configure_dependency}
        "${assets}/*.cpp" "${assets}/*.cc" "${assets}/*.cxx"
        "${assets}/*.h" "${assets}/*.hh" "${assets}/*.hpp" "${assets}/*.hxx" "${assets}/*.inl")
    list(APPEND scripts "${hiro_Player_cpp}" "${hiro_Player_h}" "${hiro_Goal_cpp}" "${hiro_Goal_h}")
    list(REMOVE_DUPLICATES scripts)
    list(SORT scripts)
    set(${output} "${scripts}" PARENT_SCOPE)
endfunction()

function(hiro_managed_sources source assets output)
    hiro_gameplay_sources("${source}" "${assets}")
    file(GLOB_RECURSE runtime LIST_DIRECTORIES false
        "${source}/Game/Managed/*.cs" "${source}/Game/Managed/*.csproj")
    list(FILTER runtime EXCLUDE REGEX "/Game/Managed/(bin|obj)/")
    file(GLOB_RECURSE scripts LIST_DIRECTORIES false "${assets}/*.cs")
    list(APPEND runtime ${scripts} "${hiro_Player_cs}" "${hiro_Goal_cs}")
    list(REMOVE_DUPLICATES runtime)
    list(SORT runtime)
    set(${output} "${runtime}" PARENT_SCOPE)
endfunction()
