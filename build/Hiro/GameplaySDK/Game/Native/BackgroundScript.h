#pragma once

#include <array>
#include <cmath>
#include <Hiro/Camera2D.h>

namespace Hiro::Game
{
// Receives the saved camera as a starting point on each gameplay frame.
inline void UpdateCamera(Camera2D& camera, float elapsedSeconds)
{
    // Set camera.position or camera.zoomPercent here to override the project view.
    (void)camera;
    (void)elapsedSeconds;
}

// Native gameplay sets the baseline color for this frame.
inline std::array<float, 4> UpdateBackground(float elapsedSeconds)
{
    return {0.20f + 0.12f * std::sin(elapsedSeconds), 0.12f, 0.20f, 1.0f};
}

inline float MoveHorizontal(float current, float direction, float deltaSeconds)
{
    return current + direction * deltaSeconds * 0.8f;
}
}
