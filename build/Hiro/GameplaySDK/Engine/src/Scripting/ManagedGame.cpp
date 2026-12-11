#include "ManagedGame.h"

#include <windows.h>

#include "Core/Log.h"

#include <filesystem>
#include <format>
#include <vector>

#include <coreclr_delegates.h>
#include <hostfxr.h>
#include <nethost.h>

namespace
{
void __cdecl WriteManagedLog(int level, const char* message)
{
    Hiro::WriteLog(static_cast<Hiro::LogLevel>(level), message);
}
}

bool ManagedGame::Initialize()
{
    // Resolve the game assembly relative to the executable instead of the working directory.
    std::vector<wchar_t> executablePath(32768);
    const DWORD length = GetModuleFileNameW(nullptr, executablePath.data(),
        static_cast<DWORD>(executablePath.size()));
    if (length == 0 || length >= executablePath.size())
    {
        Hiro::LogWin32Error("GetModuleFileNameW", GetLastError());
        return false;
    }

    const auto managedDirectory = std::filesystem::path(executablePath.data()).parent_path() / L"Managed";
    const auto assembly = managedDirectory / L"Hiro.Game.dll";
    const auto config = managedDirectory / L"Hiro.Game.runtimeconfig.json";

    std::vector<char_t> hostPath(32768);
    size_t hostPathSize = hostPath.size();
    const get_hostfxr_parameters parameters{sizeof(parameters), assembly.c_str(), nullptr};
    if (const int status = get_hostfxr_path(hostPath.data(), &hostPathSize, &parameters); status != 0)
    {
        Hiro::LogError(std::format("Could not locate hostfxr (0x{:08X}). Install the x64 .NET runtime.",
            static_cast<unsigned int>(status)).c_str());
        return false;
    }

    // The CLR is process-wide. Keep the hosting library loaded while managed code can run.
    const HMODULE host = LoadLibraryExW(hostPath.data(), nullptr,
        LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (!host)
    {
        Hiro::LogWin32Error("LoadLibraryExW (hostfxr.dll)", GetLastError());
        return false;
    }

    const auto initialize = reinterpret_cast<hostfxr_initialize_for_runtime_config_fn>(
        GetProcAddress(host, "hostfxr_initialize_for_runtime_config"));
    const auto getDelegate = reinterpret_cast<hostfxr_get_runtime_delegate_fn>(
        GetProcAddress(host, "hostfxr_get_runtime_delegate"));
    const auto close = reinterpret_cast<hostfxr_close_fn>(GetProcAddress(host, "hostfxr_close"));
    if (!initialize || !getDelegate || !close)
    {
        Hiro::LogError("hostfxr.dll is missing required hosting functions.");
        return false;
    }

    hostfxr_handle context = nullptr;
    int status = initialize(config.c_str(), nullptr, &context);
    if (status < 0 || !context)
    {
        if (context)
            close(context);
        Hiro::LogError(std::format("Could not initialize .NET (0x{:08X}).",
            static_cast<unsigned int>(status)).c_str());
        return false;
    }

    void* loaderAddress = nullptr;
    status = getDelegate(context, hdt_load_assembly_and_get_function_pointer, &loaderAddress);
    // Closing this context releases the host handle while the CLR stays active.
    close(context);
    if (status != 0 || !loaderAddress)
    {
        Hiro::LogError(std::format("Could not get the .NET assembly loader (0x{:08X}).",
            static_cast<unsigned int>(status)).c_str());
        return false;
    }

    const auto loadAssembly = reinterpret_cast<load_assembly_and_get_function_pointer_fn>(loaderAddress);
    void* reloadAddress = nullptr;
    status = loadAssembly(assembly.c_str(), L"Hiro.Engine.GameplayReload, Hiro.Game", L"Load",
        UNMANAGEDCALLERSONLY_METHOD, nullptr, &reloadAddress);
    if (status != 0 || !reloadAddress)
    {
        Hiro::LogError(std::format("Could not bind the C# reload bootstrap (0x{:08X}).",
            static_cast<unsigned int>(status)).c_str());
        return false;
    }
    m_reload = reinterpret_cast<ReloadFunction>(reloadAddress);
    return Reload(assembly);
}

bool ManagedGame::Reload(const std::filesystem::path& assembly)
{
    void* entries[6]{};
    if (!m_reload(assembly.c_str(), WriteManagedLog, entries))
        return false;
    m_update = reinterpret_cast<UpdateFunction>(entries[0]);
    m_moveVertical = reinterpret_cast<MoveFunction>(entries[1]);
    m_updateCamera = reinterpret_cast<CameraFunction>(entries[2]);
    m_updatePlayer = reinterpret_cast<PlayerFunction>(entries[3]);
    m_onGoalReached = reinterpret_cast<GoalFunction>(entries[4]);
    m_beginComponent = reinterpret_cast<ComponentFunction>(entries[5]);
    return true;
}

void ManagedGame::UpdateCamera(Hiro::Camera2D& camera, float elapsedSeconds) const
{
    const auto updated = m_updateCamera({camera.position[0], camera.position[1], camera.zoomPercent}, elapsedSeconds);
    camera = {{updated.x, updated.y}, updated.zoomPercent};
}
