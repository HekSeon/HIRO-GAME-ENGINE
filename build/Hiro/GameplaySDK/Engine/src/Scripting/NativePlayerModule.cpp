#include "NativePlayerModule.h"
#include "Core/Log.h"

namespace Hiro
{
bool NativePlayerModule::BeginComponent(std::string_view name, unsigned objectIndex, int value) const
{
    using ValueCallback = void(__cdecl*)(unsigned, int, void (__cdecl*)(const char*));
    const auto valueSymbol = std::format("HiroBeginPlayWithValue_{}", name);
    if (const auto callback = reinterpret_cast<ValueCallback>(GetProcAddress(m_module, valueSymbol.c_str())))
    {
        callback(objectIndex, value, LogInfo);
        return true;
    }
    using Callback = void(__cdecl*)(unsigned, void (__cdecl*)(const char*));
    const auto symbol = std::format("HiroBeginPlay_{}", name);
    const auto callback = reinterpret_cast<Callback>(GetProcAddress(m_module, symbol.c_str()));
    if (!callback)
        return false;
    callback(objectIndex, LogInfo);
    return true;
}
NativePlayerModule::~NativePlayerModule()
{
    if (m_module)
        FreeLibrary(m_module);
    std::error_code error;
    if (!m_snapshot.empty())
        std::filesystem::remove(m_snapshot, error);
}

bool NativePlayerModule::Load(const std::filesystem::path& library)
{
    const auto module = LoadLibraryExW(library.c_str(), nullptr,
        LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!module)
    {
        LogWin32Error("Load native player module", GetLastError());
        return false;
    }
    const auto update = reinterpret_cast<UpdateFunction>(GetProcAddress(module, "HiroUpdatePlayerV1"));
    const auto goal = reinterpret_cast<GoalFunction>(GetProcAddress(module, "HiroOnGoalReachedV1"));
    const auto background = reinterpret_cast<BackgroundFunction>(GetProcAddress(module, "HiroUpdateBackgroundV1"));
    const auto camera = reinterpret_cast<CameraFunction>(GetProcAddress(module, "HiroUpdateCameraV1"));
    const auto move = reinterpret_cast<MoveFunction>(GetProcAddress(module, "HiroMoveHorizontalV1"));
    if (!update || !goal || !background || !camera || !move)
    {
        LogError("The native gameplay module is missing a required V1 entry point.");
        FreeLibrary(module);
        return false;
    }

    // Keep the current controller available until its replacement has been validated.
    if (m_module)
        FreeLibrary(m_module);
    m_module = module;
    m_update = update;
    m_goal = goal;
    m_background = background;
    m_camera = camera;
    m_move = move;
    return true;
}

std::array<float, 4> NativePlayerModule::UpdateBackground(float elapsedSeconds) const
{
    std::array<float, 4> color{};
    m_background(elapsedSeconds, &color);
    return color;
}

void NativePlayerModule::OnGoalReached() const
{
    // Write into the host's shared console history from the gameplay DLL.
    m_goal(LogInfo);
}

bool NativePlayerModule::Reload(const std::filesystem::path& library)
{
    // Load a private copy so the next build can replace the DLL on disk.
    const auto snapshot = library.parent_path() /
        std::format(L"HiroNativePlayer-{}-{}.dll", GetCurrentProcessId(), GetTickCount64());
    std::error_code error;
    if (!std::filesystem::copy_file(library, snapshot, error))
    {
        LogError("Could not copy the rebuilt native player module.");
        return false;
    }
    if (!Load(snapshot))
    {
        std::filesystem::remove(snapshot, error);
        return false;
    }
    if (!m_snapshot.empty())
        std::filesystem::remove(m_snapshot, error);
    m_snapshot = snapshot;
    return true;
}

SamplePlatformer::PlayerStep NativePlayerModule::Update(float horizontal, float jumpSpeed, float deltaSeconds,
    float speedMultiplier, float verticalSpeed) const
{
    SamplePlatformer::PlayerStep step{};
    m_update(horizontal, jumpSpeed, deltaSeconds, speedMultiplier, verticalSpeed, &step);
    return step;
}
}
