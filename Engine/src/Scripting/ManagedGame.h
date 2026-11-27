#pragma once

#include <Hiro/Camera2D.h>
#include <cstdint>

class ManagedGame
{
public:
    bool Initialize();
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
};
