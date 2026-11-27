#include "NativePlayerModule.h"
#include "Core/Log.h"

namespace Hiro
{
NativePlayerModule::~NativePlayerModule()
{
    if (m_module)
        FreeLibrary(m_module);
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
    if (!update)
    {
        LogError("The native player module is missing its V1 entry point.");
        FreeLibrary(module);
        return false;
    }

    // Keep the current controller available until its replacement has been validated.
    if (m_module)
        FreeLibrary(m_module);
    m_module = module;
    m_update = update;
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
