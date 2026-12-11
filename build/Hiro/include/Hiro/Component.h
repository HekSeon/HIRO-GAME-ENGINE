#pragma once

// NAME matches the source file stem. objectIndex is the zero-based scene object.
#define HIRO_BEGIN_PLAY_COMPONENT(NAME) \
    extern "C" __declspec(dllexport) void __cdecl HiroBeginPlay_##NAME( \
        unsigned objectIndex, void (__cdecl* log)(const char*))

#define HIRO_BEGIN_PLAY_COMPONENT_WITH_VALUE(NAME) \
    extern "C" __declspec(dllexport) void __cdecl HiroBeginPlayWithValue_##NAME( \
        unsigned objectIndex, int value, void (__cdecl* log)(const char*))
