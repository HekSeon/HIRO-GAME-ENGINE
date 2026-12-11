#pragma once

#include "Player.h"
#include "Goal.h"
#include <Hiro/Camera2D.h>

#include <filesystem>
#include <string_view>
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
    bool BeginComponent(std::string_view name, unsigned objectIndex, int value) const;
    std::array<float, 4> UpdateBackground(float elapsedSeconds) const;
    void UpdateCamera(Camera2D& camera, float elapsedSeconds) const { m_camera(&camera, elapsedSeconds); }
    float MoveHorizontal(float current, float direction, float deltaSeconds) const { return m_move(current, direction, deltaSeconds); }
    SamplePlatformer::PlayerStep Update(float horizontal, float jumpSpeed, float deltaSeconds,
        float speedMultiplier, float verticalSpeed) const;

private:
    using UpdateFunction = void(__cdecl*)(float, float, float, float, float, SamplePlatformer::PlayerStep*);
    HMODULE m_module = nullptr;
    UpdateFunction m_update = nullptr;
    using GoalFunction = void(__cdecl*)(SamplePlatformer::GoalLogger);
    GoalFunction m_goal = nullptr;
    using BackgroundFunction = void(__cdecl*)(float, std::array<float, 4>*);
    BackgroundFunction m_background = nullptr;
    using CameraFunction = void(__cdecl*)(Camera2D*, float);
    CameraFunction m_camera = nullptr;
    using MoveFunction = float(__cdecl*)(float, float, float);
    MoveFunction m_move = nullptr;
    std::filesystem::path m_snapshot;
};
}
