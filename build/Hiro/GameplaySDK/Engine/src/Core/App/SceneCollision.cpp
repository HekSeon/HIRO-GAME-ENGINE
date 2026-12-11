#include "SceneCollision.h"
#include "Renderer/BasicShaders.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Hiro
{
MeshBounds GetMeshBounds(const MeshDraw& mesh)
{
    constexpr float infinity = std::numeric_limits<float>::infinity();
    MeshBounds bounds{{infinity, infinity}, {-infinity, -infinity}};
    const auto range = GetMeshRange(mesh.shape);
    const float cosine = std::cos(mesh.meshRotation);
    const float sine = std::sin(mesh.meshRotation);
    for (UINT index = range.first; index < range.first + range.count; ++index)
    {
        const auto& p = PreviewVertices[index].position;
        const float y = p[1] * mesh.verticalAspect;
        const std::array point{
            (cosine * p[0] - sine * y) * mesh.meshScale + mesh.meshPosition[0],
            (sine * p[0] + cosine * y) * mesh.meshScale + mesh.meshPosition[1]};
        for (size_t axis = 0; axis < point.size(); ++axis)
        {
            bounds.low[axis] = (std::min)(bounds.low[axis], point[axis]);
            bounds.high[axis] = (std::max)(bounds.high[axis], point[axis]);
        }
    }
    return bounds;
}

std::array<float, 2> ResolveSceneMovement(const SceneFrame& frame, size_t player, std::uint32_t obstacles,
    std::array<float, 2> offset, const std::array<float, 2>& desired)
{
    if (offset == desired)
        return desired;

    const auto body = GetMeshBounds(frame.meshes[player]);
    // Sweep one axis at a time so diagonal motion can slide along a wall.
    for (size_t axis = 0; axis < offset.size(); ++axis)
    {
        // Partially visible meshes can move inward without snapping to the edge.
        const float lower = (std::min)(offset[axis], -1.0f - body.low[axis]);
        const float upper = (std::max)(offset[axis], 1.0f - body.high[axis]);
        float move = std::clamp(desired[axis], lower, upper) - offset[axis];
        const size_t cross = 1 - axis;
        for (size_t index = 0; index < frame.meshes.size(); ++index)
        {
            if (index == player || !(obstacles & (std::uint32_t{1} << index)))
                continue;

            const auto wall = GetMeshBounds(frame.meshes[index]);
            if (body.high[cross] + offset[cross] <= wall.low[cross] ||
                body.low[cross] + offset[cross] >= wall.high[cross])
                continue;

            const float forwardGap = wall.low[axis] - (body.high[axis] + offset[axis]);
            const float backwardGap = wall.high[axis] - (body.low[axis] + offset[axis]);
            constexpr float tolerance = 0.00001f;
            if (move > 0.0f && forwardGap >= -tolerance)
                move = (std::min)(move, (std::max)(0.0f, forwardGap));
            else if (move < 0.0f && backwardGap <= tolerance)
                move = (std::max)(move, (std::min)(0.0f, backwardGap));
        }
        offset[axis] += move;
    }
    return offset;
}

bool ReachedSceneGoal(const SceneFrame& frame, size_t player, int goal, const std::array<float, 2>& offset)
{
    if (goal < 0 || static_cast<size_t>(goal) == player)
        return false;
    const auto body = GetMeshBounds(frame.meshes[player]);
    const auto target = GetMeshBounds(frame.meshes[goal]);
    for (size_t axis = 0; axis < offset.size(); ++axis)
    {
        if (body.high[axis] + offset[axis] <= target.low[axis] ||
            body.low[axis] + offset[axis] >= target.high[axis])
            return false;
    }
    return true;
}

std::optional<std::array<float, 2>> TouchCheckpoint(const SceneFrame& frame, size_t player,
    int checkpoint, const std::array<float, 2>& movement)
{
    if (checkpoint < 0)
        return std::nullopt;
    const auto body = GetMeshBounds(frame.meshes[player]);
    const auto platform = GetMeshBounds(frame.meshes[checkpoint]);
    const float foot = body.low[1] + movement[1];
    if (std::abs(foot - platform.high[1]) > 0.002f ||
        body.high[0] + movement[0] <= platform.low[0] || body.low[0] + movement[0] >= platform.high[0])
        return std::nullopt;
    return std::array{(platform.low[0] + platform.high[0] - body.low[0] - body.high[0]) / 2.0f,
        platform.high[1] - body.low[1]};
}
}
