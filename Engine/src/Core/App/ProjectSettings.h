#pragma once

#include "Renderer/Renderer.h"
#include <Hiro/Camera2D.h>

#include <filesystem>
#include <cstdint>
#include <string>
#include <string_view>

namespace Hiro
{
inline constexpr int DefaultTintPercent = 100;
inline constexpr int MaxTintPercent = 200;
inline constexpr int MaxPositionPercent = 100;
inline constexpr int MinMeshScale = 25;
inline constexpr int DefaultMeshScale = 100;
inline constexpr int MaxMeshScale = 150;
inline constexpr int MaxMeshRotation = 180;
inline constexpr size_t MaxSceneMeshes = 32;
inline constexpr int MaxMeshNameLength = 40;

struct MeshSettings
{
    std::array<int, 2> position{};
    int scale = DefaultMeshScale;
    int rotation = 0;
    MeshShape shape = MeshShape::Triangle;
    COLORREF tint = RGB(255, 255, 255);
    std::wstring name;
    int heightPercent = 100;
    bool operator==(const MeshSettings&) const = default;
};

struct PlayerControls
{
    int jumpHeightPercent = 100;
    std::array<int, 3> keys{};
    bool operator==(const PlayerControls&) const = default;
};

enum class GoalScript { FollowPlayer, Native, Managed, None };
struct ComponentScript
{
    std::string file;
    int value = 0;
    bool operator==(const ComponentScript&) const = default;
};
inline constexpr int ComponentValueLimit = 1000000;
using SceneScripts = std::array<std::vector<ComponentScript>, MaxSceneMeshes>;
bool IsComponentScript(std::string_view file);

inline bool IsPlayerKey(int key)
{
    return key == 0 || key == VK_SPACE || (key >= VK_LEFT && key <= VK_DOWN) ||
        (key >= 'A' && key <= 'Z' && key != 'R') || (key >= '0' && key <= '9');
}

struct ProjectSettings
{
    GraphicsApi graphicsApi = GraphicsApi::Direct3D11;
    std::array<int, 3> backgroundTint{DefaultTintPercent, DefaultTintPercent, DefaultTintPercent};
    std::array<int, 2> meshPosition{};
    int meshScale = DefaultMeshScale;
    int meshRotation = 0;
    std::vector<MeshSettings> extraMeshes;
    COLORREF meshTint = RGB(255, 255, 255);
    size_t playerMesh = 0;
    std::uint32_t obstacleMask = 0;
    int goalMesh = -1;
    std::wstring meshName;
    int playerSpeedPercent = 100;
    Camera2D camera;
    bool platformer = false;
    bool managedPlayer = false;
    PlayerControls playerControls;
    bool playerScriptRemoved = false;
    GoalScript goalScript = GoalScript::FollowPlayer;
    bool amberGrove = false;
    int checkpointMesh = -1;
    SceneScripts componentScripts;
    bool operator==(const ProjectSettings&) const = default;
};

bool LoadProject(const std::filesystem::path& path, ProjectSettings& settings);
bool SaveProject(const std::filesystem::path& path, const ProjectSettings& settings, bool replaceExisting = true);
bool IsValidMeshName(const std::wstring& name);
void ApplyCamera(SceneFrame& frame, const Camera2D& camera);
size_t DrawAmberGrove(SceneFrame& frame, const Camera2D& camera, size_t objectCount,
    size_t player, std::uint32_t obstacles, int goal, int checkpoint, const std::filesystem::path& assets);
ClearColor ApplyBackgroundTint(ClearColor color, const std::array<int, 3>& tint);
SceneFrame BuildSceneFrame(ClearColor color, const std::array<int, 3>& tint,
    const MeshSettings& primary,
    const std::vector<MeshSettings>& extraMeshes);
}
