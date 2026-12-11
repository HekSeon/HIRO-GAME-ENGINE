#pragma once

#include <Hiro/Camera2D.h>
#include <cstdint>
#include <filesystem>
#include "Player.h"

class ManagedGame
{
public:
    bool Initialize();
    bool Reload(const std::filesystem::path& assembly);
    void OnGoalReached() const { m_onGoalReached(); }
    bool BeginComponent(const wchar_t* name, unsigned objectIndex, int value) const
    {
        return m_beginComponent(name, objectIndex, value) != 0;
    }
    Hiro::SamplePlatformer::PlayerStep UpdatePlayer(float horizontal, float jumpSpeed, float deltaSeconds,
        float speedMultiplier, float verticalSpeed) const
    {
        return m_updatePlayer(horizontal, jumpSpeed, deltaSeconds, speedMultiplier, verticalSpeed);
    }
    void UpdateCamera(Hiro::Camera2D& camera, float elapsedSeconds) const;
    float Update(float elapsedSeconds) const { return m_update(elapsedSeconds); }
    float MoveVertical(float current, float direction, float deltaSeconds) const
    {
        return m_moveVertical(current, direction, deltaSeconds);
    }

private:
    using LogCallback = void(__cdecl*)(int, const char*);
    using ReloadFunction = int(__cdecl*)(const wchar_t*, LogCallback, void**);
    ReloadFunction m_reload = nullptr;
    using UpdateFunction = float(__cdecl*)(float elapsedSeconds);
    UpdateFunction m_update = nullptr;
    using MoveFunction = float(__cdecl*)(float, float, float);
    MoveFunction m_moveVertical = nullptr;
    // Match the sequential C# layout across the x64 CLR boundary.
    struct CameraData
    {
        std::int32_t x;
        std::int32_t y;
        std::int32_t zoomPercent;
    };
    using CameraFunction = CameraData(__cdecl*)(CameraData, float);
    CameraFunction m_updateCamera = nullptr;
    using PlayerFunction = Hiro::SamplePlatformer::PlayerStep(__cdecl*)(float, float, float, float, float);
    PlayerFunction m_updatePlayer = nullptr;
    using GoalFunction = void(__cdecl*)();
    GoalFunction m_onGoalReached = nullptr;
    using ComponentFunction = int(__cdecl*)(const wchar_t*, unsigned, int);
    ComponentFunction m_beginComponent = nullptr;
};
