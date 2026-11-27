#pragma once

#include "Renderer/Renderer.h"

#include <filesystem>

namespace Hiro
{
inline constexpr int DefaultTintPercent = 100;
inline constexpr int MaxTintPercent = 200;
inline constexpr int MaxPositionPercent = 50;

struct ProjectSettings
{
    GraphicsApi graphicsApi = GraphicsApi::Direct3D11;
    std::array<int, 3> backgroundTint{DefaultTintPercent, DefaultTintPercent, DefaultTintPercent};
    std::array<int, 2> meshPosition{};
    bool operator==(const ProjectSettings&) const = default;
};

bool LoadProject(const std::filesystem::path& path, ProjectSettings& settings);
bool SaveProject(const std::filesystem::path& path, const ProjectSettings& settings, bool replaceExisting = true);
ClearColor ApplyBackgroundTint(ClearColor color, const std::array<int, 3>& tint);
SceneFrame BuildSceneFrame(ClearColor color, const std::array<int, 3>& tint,
    const std::array<int, 2>& position);
}
