#include "Player.h"
#include "Goal.h"
#include "BackgroundScript.h"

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

extern "C" __declspec(dllexport) void __cdecl HiroUpdateBackgroundV1(float elapsedSeconds, std::array<float, 4>* result)
{
    *result = Hiro::Game::UpdateBackground(elapsedSeconds);
}

extern "C" __declspec(dllexport) void __cdecl HiroUpdateCameraV1(Hiro::Camera2D* camera, float elapsedSeconds)
{
    Hiro::Game::UpdateCamera(*camera, elapsedSeconds);
}

extern "C" __declspec(dllexport) float __cdecl HiroMoveHorizontalV1(float current, float direction, float deltaSeconds)
{
    return Hiro::Game::MoveHorizontal(current, direction, deltaSeconds);
}
