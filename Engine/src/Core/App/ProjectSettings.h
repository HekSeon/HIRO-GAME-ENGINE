#pragma once

#include "Renderer/Renderer.h"

#include <filesystem>

namespace Hiro
{
inline constexpr int DefaultTintPercent = 100;
inline constexpr int MaxTintPercent = 200;

struct ProjectSettings
{
    GraphicsApi graphicsApi = GraphicsApi::Direct3D11;
    std::array<int, 3> backgroundTint{DefaultTintPercent, DefaultTintPercent, DefaultTintPercent};
};

bool LoadProject(const std::filesystem::path& path, ProjectSettings& settings);
bool SaveProject(const std::filesystem::path& path, const ProjectSettings& settings);
ClearColor ApplyBackgroundTint(ClearColor color, const std::array<int, 3>& tint);
}
