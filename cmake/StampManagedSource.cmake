cmake_path(NORMAL_PATH SOURCE)
file(GLOB_RECURSE inputs LIST_DIRECTORIES false
    "${SOURCE}/Game/Managed/*.cs" "${SOURCE}/Game/Managed/*.csproj"
    "${SOURCE}/SamplePlatformer/Assets/*.cs")
list(FILTER inputs EXCLUDE REGEX "/(bin|obj)/")
list(SORT inputs)
set(manifest "")
foreach(input IN LISTS inputs)
    file(SHA256 "${input}" hash)
    string(APPEND manifest "${input}:${hash}\n")
endforeach()
string(SHA256 fingerprint "${manifest}")
file(WRITE "${STAMP}" "${fingerprint}")
