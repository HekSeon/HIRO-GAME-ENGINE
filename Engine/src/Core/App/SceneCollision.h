#pragma once

#include <optional>

#include "Renderer/Renderer.h"
#include <cstdint>

namespace Hiro
{
struct MeshBounds
{
    std::array<float, 2> low;
    std::array<float, 2> high;
};
MeshBounds GetMeshBounds(const MeshDraw& mesh);
std::optional<std::array<float, 2>> TouchCheckpoint(const SceneFrame& frame, size_t player,
    int checkpoint, const std::array<float, 2>& movement);

std::array<float, 2> ResolveSceneMovement(const SceneFrame& frame, size_t player, std::uint32_t obstacles,
    std::array<float, 2> offset, const std::array<float, 2>& desired);
bool ReachedSceneGoal(const SceneFrame& frame, size_t player, int goal, const std::array<float, 2>& offset);
}
