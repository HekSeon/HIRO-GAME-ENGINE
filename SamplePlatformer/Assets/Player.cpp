#include "Player.h"

namespace Hiro::SamplePlatformer
{
PlayerStep UpdatePlayer(float horizontal, bool jump, float deltaSeconds, float speedMultiplier, float verticalSpeed)
{
    constexpr float moveSpeed = 0.8f;
    constexpr float jumpSpeed = 1.65f;
    constexpr float gravity = 3.8f;
    if (jump)
        verticalSpeed = jumpSpeed;
    return {horizontal * moveSpeed * speedMultiplier * deltaSeconds,
        verticalSpeed - gravity * deltaSeconds};
}
}
