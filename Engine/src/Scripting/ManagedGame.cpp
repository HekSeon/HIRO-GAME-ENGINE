#include "ManagedGame.h"

#include <windows.h>

#include <cstdio>
#include <filesystem>
#include <vector>

#include <coreclr_delegates.h>
#include <hostfxr.h>
#include <nethost.h>

bool ManagedGame::Initialize()
{
    // Resolve the game assembly relative to the executable instead of the working directory.
    std::vector<wchar_t> executablePath(32768);
    const DWORD length = GetModuleFileNameW(nullptr, executablePath.data(),
        static_cast<DWORD>(executablePath.size()));
    if (length == 0 || length >= executablePath.size())
        return false;

    const auto managedDirectory = std::filesystem::path(executablePath.data()).parent_path() / L"Managed";
    const auto assembly = managedDirectory / L"Hiro.Game.dll";
    const auto config = managedDirectory / L"Hiro.Game.runtimeconfig.json";

    std::vector<char_t> hostPath(32768);
    size_t hostPathSize = hostPath.size();
    const get_hostfxr_parameters parameters{sizeof(parameters), assembly.c_str(), nullptr};
    if (const int status = get_hostfxr_path(hostPath.data(), &hostPathSize, &parameters); status != 0)
    {
        std::fprintf(stderr, "Could not locate hostfxr (0x%08X). Install the x64 .NET runtime.\n",
            static_cast<unsigned int>(status));
        return false;
    }

    // The CLR is process-wide. Keep the hosting library loaded while managed code can run.
    const HMODULE host = LoadLibraryExW(hostPath.data(), nullptr,
        LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (!host)
    {
        std::fprintf(stderr, "Could not load hostfxr.dll (Win32 error %lu).\n", GetLastError());
        return false;
    }

    const auto initialize = reinterpret_cast<hostfxr_initialize_for_runtime_config_fn>(
        GetProcAddress(host, "hostfxr_initialize_for_runtime_config"));
    const auto getDelegate = reinterpret_cast<hostfxr_get_runtime_delegate_fn>(
        GetProcAddress(host, "hostfxr_get_runtime_delegate"));
    const auto close = reinterpret_cast<hostfxr_close_fn>(GetProcAddress(host, "hostfxr_close"));
    if (!initialize || !getDelegate || !close)
        return false;

    hostfxr_handle context = nullptr;
    int status = initialize(config.c_str(), nullptr, &context);
    if (status < 0 || !context)
    {
        if (context)
            close(context);
        std::fprintf(stderr, "Could not initialize .NET (0x%08X).\n", static_cast<unsigned int>(status));
        return false;
    }

    void* loaderAddress = nullptr;
    status = getDelegate(context, hdt_load_assembly_and_get_function_pointer, &loaderAddress);
    // Closing this context releases the host handle while the CLR stays active.
    close(context);
    if (status != 0 || !loaderAddress)
    {
        std::fprintf(stderr, "Could not get the .NET assembly loader (0x%08X).\n",
            static_cast<unsigned int>(status));
        return false;
    }

    const auto loadAssembly = reinterpret_cast<load_assembly_and_get_function_pointer_fn>(loaderAddress);
    void* updateAddress = nullptr;
    status = loadAssembly(assembly.c_str(), L"Hiro.Game.BackgroundScript, Hiro.Game", L"Update",
        UNMANAGEDCALLERSONLY_METHOD, nullptr, &updateAddress);
    if (status != 0 || !updateAddress)
    {
        std::fprintf(stderr, "Could not bind the C# Update method (0x%08X).\n",
            static_cast<unsigned int>(status));
        return false;
    }

    m_update = reinterpret_cast<UpdateFunction>(updateAddress);
    return true;
}
