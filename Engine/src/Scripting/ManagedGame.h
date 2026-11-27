#pragma once

#include <Hiro/Camera2D.h>
#include <cstdint>
#include "Player.h"

class ManagedGame
{
public:
    bool Initialize();
    void OnGoalReached() const { m_onGoalReached(); }
    Hiro::SamplePlatformer::PlayerStep UpdatePlayer(float horizontal, bool jump, float deltaSeconds,
        float speedMultiplier, float verticalSpeed) const
    {
        return m_updatePlayer(horizontal, jump ? 1 : 0, deltaSeconds, speedMultiplier, verticalSpeed);
    }
    void UpdateCamera(Hiro::Camera2D& camera, float elapsedSeconds) const;
    float Update(float elapsedSeconds) const { return m_update(elapsedSeconds); }
    float MoveVertical(float current, float direction, float deltaSeconds) const
    {
        return m_moveVertical(current, direction, deltaSeconds);
    }

private:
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
    using PlayerFunction = Hiro::SamplePlatformer::PlayerStep(__cdecl*)(float, std::int32_t, float, float, float);
    PlayerFunction m_updatePlayer = nullptr;
    using GoalFunction = void(__cdecl*)();
    GoalFunction m_onGoalReached = nullptr;
};
