#include "Player.h"

namespace Hiro::SamplePlatformer
{
PlayerStep Player::UpdatePlayer(float horizontal, float jumpSpeed, float deltaSeconds,
    float speedMultiplier, float verticalSpeed)
{
    constexpr float moveSpeed = 0.8f;
    constexpr float gravity = 3.8f;
    if (jumpSpeed > 0.0f)
        verticalSpeed = jumpSpeed;
    return {horizontal * moveSpeed * speedMultiplier * deltaSeconds,
        verticalSpeed - gravity * deltaSeconds};
}
}
