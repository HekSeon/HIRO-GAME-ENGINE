#pragma once

#include "Player.h"
#include "Goal.h"

#include <filesystem>
#include <windows.h>

namespace Hiro
{
class NativePlayerModule
{
public:
    NativePlayerModule() = default;
    ~NativePlayerModule();
    NativePlayerModule(const NativePlayerModule&) = delete;
    NativePlayerModule& operator=(const NativePlayerModule&) = delete;

    bool Load(const std::filesystem::path& library);
    bool Reload(const std::filesystem::path& library);
    void OnGoalReached() const;
    SamplePlatformer::PlayerStep Update(float horizontal, float jumpSpeed, float deltaSeconds,
        float speedMultiplier, float verticalSpeed) const;

private:
    using UpdateFunction = void(__cdecl*)(float, float, float, float, float, SamplePlatformer::PlayerStep*);
    HMODULE m_module = nullptr;
    UpdateFunction m_update = nullptr;
    using GoalFunction = void(__cdecl*)(SamplePlatformer::GoalLogger);
    GoalFunction m_goal = nullptr;
    std::filesystem::path m_snapshot;
};
}
