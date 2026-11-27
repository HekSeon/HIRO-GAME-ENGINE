#include "NativePlayerModule.h"
#include "Core/Log.h"

namespace Hiro
{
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
    if (!update || !goal)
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
    return true;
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
