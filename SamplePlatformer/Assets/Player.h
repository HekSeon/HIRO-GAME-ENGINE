#pragma once

namespace Hiro::SamplePlatformer
{
struct PlayerStep
{
    float horizontalOffset;
    float verticalSpeed;
};

PlayerStep UpdatePlayer(float horizontal, bool jump, float deltaSeconds, float speedMultiplier, float verticalSpeed);
}
