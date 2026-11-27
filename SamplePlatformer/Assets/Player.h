#pragma once

namespace Hiro::SamplePlatformer
{
struct PlayerStep
{
    float horizontalOffset;
    float verticalSpeed;
};
class Player
{
public:
    static PlayerStep UpdatePlayer(float horizontal, float jumpSpeed, float deltaSeconds,
        float speedMultiplier, float verticalSpeed);
};
}
