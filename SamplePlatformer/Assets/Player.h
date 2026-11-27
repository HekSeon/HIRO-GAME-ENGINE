#pragma once

namespace Hiro::SamplePlatformer
{
struct PlayerStep
{
    float horizontalOffset;
    float verticalSpeed;
};

PlayerStep UpdatePlayer(float horizontal, float jumpSpeed, float deltaSeconds, float speedMultiplier, float verticalSpeed);
}
