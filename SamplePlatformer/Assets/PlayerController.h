#pragma once

#include <array>

namespace Hiro::SamplePlatformer
{
class PlayerController
{
public:
    template<class ResolveMovement>
    std::array<float, 2> Step(const std::array<float, 2>& position, float horizontal, bool jump,
        float deltaSeconds, float speedMultiplier, const ResolveMovement& resolve)
    {
        constexpr float moveSpeed = 0.8f;
        constexpr float jumpSpeed = 1.65f;
        constexpr float gravity = 3.8f;

        // Use the same collision resolver for the ground probe and actual movement.
        const std::array footProbe{position[0], position[1] - 0.001f};
        if (jump && !m_jumpHeld && resolve(position, footProbe)[1] > footProbe[1])
            m_verticalSpeed = jumpSpeed;
        m_jumpHeld = jump;
        m_verticalSpeed -= gravity * deltaSeconds;

        const std::array desired{position[0] + horizontal * moveSpeed * speedMultiplier * deltaSeconds,
            position[1] + m_verticalSpeed * deltaSeconds};
        const auto moved = resolve(position, desired);
        if (moved[1] != desired[1])
            m_verticalSpeed = 0.0f;
        return moved;
    }

private:
    float m_verticalSpeed = 0.0f;
    bool m_jumpHeld = false;
};
}
