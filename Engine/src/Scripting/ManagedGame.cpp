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
void __cdecl WriteManagedLog(Hiro::LogLevel level, const char* message)
{
    Hiro::WriteLog(level, message);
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
    void* logAddress = nullptr;
    status = loadAssembly(assembly.c_str(), L"Hiro.Engine.Log, Hiro.Game", L"InitializeFromNative",
        UNMANAGEDCALLERSONLY_METHOD, nullptr, &logAddress);
    if (status != 0 || !logAddress)
    {
        Hiro::LogError(std::format("Could not bind the C# log sink (0x{:08X}).",
            static_cast<unsigned int>(status)).c_str());
        return false;
    }
    using LogCallback = void(__cdecl*)(Hiro::LogLevel, const char*);
    using InitializeLog = void(__cdecl*)(LogCallback);
    reinterpret_cast<InitializeLog>(logAddress)(WriteManagedLog);

    void* updateAddress = nullptr;
    status = loadAssembly(assembly.c_str(), L"Hiro.Game.BackgroundScript, Hiro.Game", L"Update",
        UNMANAGEDCALLERSONLY_METHOD, nullptr, &updateAddress);
    if (status != 0 || !updateAddress)
    {
        Hiro::LogError(std::format("Could not bind the C# Update method (0x{:08X}).",
            static_cast<unsigned int>(status)).c_str());
        return false;
    }

    m_update = reinterpret_cast<UpdateFunction>(updateAddress);
    void* moveAddress = nullptr;
    status = loadAssembly(assembly.c_str(), L"Hiro.Game.BackgroundScript, Hiro.Game", L"MoveVertical",
        UNMANAGEDCALLERSONLY_METHOD, nullptr, &moveAddress);
    if (status != 0 || !moveAddress)
    {
        Hiro::LogError(std::format("Could not bind the C# MoveVertical method (0x{:08X}).",
            static_cast<unsigned int>(status)).c_str());
        return false;
    }
    m_moveVertical = reinterpret_cast<MoveFunction>(moveAddress);
    void* cameraAddress = nullptr;
    status = loadAssembly(assembly.c_str(), L"Hiro.Game.BackgroundScript, Hiro.Game", L"UpdateCameraFromNative",
        UNMANAGEDCALLERSONLY_METHOD, nullptr, &cameraAddress);
    if (status != 0 || !cameraAddress)
    {
        Hiro::LogError(std::format("Could not bind the C# camera hook (0x{:08X}).",
            static_cast<unsigned int>(status)).c_str());
        return false;
    }
    m_updateCamera = reinterpret_cast<CameraFunction>(cameraAddress);
    void* playerAddress = nullptr;
    status = loadAssembly(assembly.c_str(), L"Hiro.SamplePlatformer.Player, Hiro.Game", L"UpdateFromNative",
        UNMANAGEDCALLERSONLY_METHOD, nullptr, &playerAddress);
    if (status != 0 || !playerAddress)
    {
        Hiro::LogError(std::format("Could not bind the C# player controller (0x{:08X}).",
            static_cast<unsigned int>(status)).c_str());
        return false;
    }
    m_updatePlayer = reinterpret_cast<PlayerFunction>(playerAddress);
    void* goalAddress = nullptr;
    status = loadAssembly(assembly.c_str(), L"Hiro.SamplePlatformer.Goal, Hiro.Game", L"OnReachedFromNative",
        UNMANAGEDCALLERSONLY_METHOD, nullptr, &goalAddress);
    if (status != 0 || !goalAddress)
    {
        Hiro::LogError(std::format("Could not bind the C# goal handler (0x{:08X}).",
            static_cast<unsigned int>(status)).c_str());
        return false;
    }
    m_onGoalReached = reinterpret_cast<GoalFunction>(goalAddress);
    return true;
}

void ManagedGame::UpdateCamera(Hiro::Camera2D& camera, float elapsedSeconds) const
{
    const auto updated = m_updateCamera({camera.position[0], camera.position[1], camera.zoomPercent}, elapsedSeconds);
    camera = {{updated.x, updated.y}, updated.zoomPercent};
}
