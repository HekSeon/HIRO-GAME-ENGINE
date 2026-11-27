#include "Player.h"
#include "Goal.h"

// The versioned C entry point keeps the editor independent of C++ symbol names.
extern "C" __declspec(dllexport) void __cdecl HiroUpdatePlayerV1(float horizontal, float jumpSpeed,
    float deltaSeconds, float speedMultiplier, float verticalSpeed, Hiro::SamplePlatformer::PlayerStep* result)
{
    *result = Hiro::SamplePlatformer::Player::UpdatePlayer(horizontal, jumpSpeed, deltaSeconds, speedMultiplier, verticalSpeed);
}

extern "C" __declspec(dllexport) void __cdecl HiroOnGoalReachedV1(Hiro::SamplePlatformer::GoalLogger log)
{
    Hiro::SamplePlatformer::OnGoalReached(log);
}
