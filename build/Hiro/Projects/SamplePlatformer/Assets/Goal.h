#pragma once

namespace Hiro::SamplePlatformer
{
using GoalLogger = void(__cdecl*)(const char*);
void OnGoalReached(GoalLogger log);
}
