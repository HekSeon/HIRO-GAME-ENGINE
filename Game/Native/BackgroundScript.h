#pragma once

#include <array>
#include <cmath>

namespace Hiro::Game
{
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
