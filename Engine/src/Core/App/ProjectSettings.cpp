#include "ProjectSettings.h"
#include "Core/Log.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <numbers>
#include <string>
#include <string_view>

namespace Hiro
{
bool IsComponentScript(std::string_view file)
{
    if (file.size() > 240)
        return false;
    // Relative project paths may contain folders, but the script stem names a C++ or C# symbol.
    for (auto slash = file.find('/'); slash != file.npos; slash = file.find('/'))
    {
        const auto folder = file.substr(0, slash);
        if (folder.empty() || folder == "." || folder == ".." ||
            !std::ranges::all_of(folder, [](char c)
            {
                return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                    (c >= '0' && c <= '9') || c == '_' || c == '-' || c == ' ';
            }))
            return false;
        file.remove_prefix(slash + 1);
    }
    const auto extension = file.rfind('.');
    if (extension == file.npos || file.size() > 68 ||
        (file.substr(extension) != ".cpp" && file.substr(extension) != ".cs"))
        return false;
    const auto name = file.substr(0, extension);
    const auto letter = [](char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_'; };
    return !name.empty() && letter(name.front()) && std::ranges::all_of(name,
        [&](char c) { return letter(c) || (c >= '0' && c <= '9'); });
}

bool IsValidMeshName(const std::wstring& name)
{
    return name.size() <= MaxMeshNameLength && std::none_of(name.begin(), name.end(),
        [](wchar_t c) { return c < L' ' || c == 127; }) &&
        (name.empty() || WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS,
            name.data(), static_cast<int>(name.size()), nullptr, 0, nullptr, nullptr) > 0);
}

namespace
{
template<size_t Size>
bool ParseComponents(std::string_view text, std::array<int, Size>& values, int minimum, int maximum)
{
    for (size_t channel = 0; channel < values.size(); ++channel)
    {
        const auto comma = text.find(',');
        if ((comma == text.npos) != (channel == values.size() - 1))
            return false;

        const auto component = text.substr(0, comma);
        const char* end = component.data() + component.size();
        const auto result = std::from_chars(component.data(), end, values[channel]);
        if (result.ec != std::errc{} || result.ptr != end ||
            values[channel] < minimum || values[channel] > maximum)
            return false;

        if (comma != text.npos)
            text.remove_prefix(comma + 1);
    }
    return true;
}
}

bool LoadProject(const std::filesystem::path& path, ProjectSettings& settings)
{
    const auto extension = path.extension().native();
    if (_wcsicmp(extension.c_str(), L".hiro") != 0 && _wcsicmp(extension.c_str(), L".hero") != 0)
        return false;

    std::ifstream file(path);
    std::string version;
    std::string renderer;
    if (!std::getline(file, version) || !std::getline(file, renderer))
        return false;

    // Accept a UTF-8 byte order mark from Windows editors.
    if (version.starts_with("\xEF\xBB\xBF"))
        version.erase(0, 3);
    if (version != "hiro=1")
        return false;

    ProjectSettings loaded;
    if (renderer == "renderer=dx11")
        loaded.graphicsApi = GraphicsApi::Direct3D11;
    else if (renderer == "renderer=dx12")
        loaded.graphicsApi = GraphicsApi::Direct3D12;
    else if (renderer == "renderer=opengl")
        loaded.graphicsApi = GraphicsApi::OpenGL;
    else if (renderer == "renderer=vulkan")
        loaded.graphicsApi = GraphicsApi::Vulkan;
    else
        return false;

    // Older version 1 projects use the defaults for missing fields.
    constexpr std::string_view tintKey = "background_tint=";
    constexpr std::string_view positionKey = "mesh_position=";
    constexpr std::string_view scaleKey = "mesh_scale=";
    constexpr std::string_view rotationKey = "mesh_rotation=";
    constexpr std::string_view extraKey = "mesh=";
    constexpr std::string_view quadKey = "quad=";
    constexpr std::string_view tintListKey = "mesh_tints=";
    constexpr std::string_view nameKey = "mesh_name=";
    constexpr std::string_view speedKey = "player_speed=";
    constexpr std::string_view playerKey = "player_mesh=";
    constexpr std::string_view obstacleKey = "obstacle_mask=";
    constexpr std::string_view goalKey = "goal_mesh=";
    constexpr std::string_view cameraKey = "camera=";
    bool hasTint = false;
    bool hasPosition = false;
    bool hasScale = false;
    bool hasRotation = false;
    bool hasPlayer = false;
    bool hasObstacles = false;
    bool hasGoal = false;
    bool hasSpeed = false;
    std::string tintList;
    std::array<std::wstring, MaxSceneMeshes> names;
    std::string line;
    while (std::getline(file, line))
    {
        if (line.empty())
            continue;
        const std::string_view field(line);
        if (!hasTint && field.starts_with(tintKey) &&
            ParseComponents(field.substr(tintKey.size()), loaded.backgroundTint, 0, MaxTintPercent))
            hasTint = true;
        else if (!hasPosition && field.starts_with(positionKey) &&
            ParseComponents(field.substr(positionKey.size()), loaded.meshPosition, -MaxPositionPercent, MaxPositionPercent))
            hasPosition = true;
        else if (field.starts_with(cameraKey))
        {
            std::array<int, 3> camera{};
            if (!ParseComponents(field.substr(cameraKey.size()), camera, -Camera2D::CenterLimit, Camera2D::MaxZoom) ||
                camera[0] > Camera2D::CenterLimit || camera[1] > Camera2D::CenterLimit || camera[2] < Camera2D::MinZoom)
                return false;
            loaded.camera = {{camera[0], camera[1]}, camera[2]};
        }
        else if (field == "movement=platformer")
            loaded.platformer = true;
        else if (field == "art=amber_grove")
            loaded.amberGrove = true;
        else if (field.starts_with("component_script="))
        {
            const auto binding = field.substr(std::string_view("component_script=").size());
            const auto comma = binding.find(',');
            std::array<int, 1> index{};
            if (comma == binding.npos || !ParseComponents(binding.substr(0, comma), index, 0,
                static_cast<int>(MaxSceneMeshes - 1)))
                return false;
            const auto spec = binding.substr(comma + 1);
            const auto separator = spec.find(',');
            const auto fileName = spec.substr(0, separator);
            std::array<int, 1> value{};
            if (separator != spec.npos && !ParseComponents(spec.substr(separator + 1), value,
                -ComponentValueLimit, ComponentValueLimit))
                return false;
            auto& scripts = loaded.componentScripts[index[0]];
            if (!IsComponentScript(fileName) || scripts.size() >= 16 ||
                std::ranges::find(scripts, fileName, &ComponentScript::file) != scripts.end())
                return false;
            scripts.push_back({std::string(fileName), value[0]});
        }
        else if (field.starts_with("checkpoint_mesh="))
        {
            std::array<int, 1> index{};
            if (!ParseComponents(field.substr(std::string_view("checkpoint_mesh=").size()),
                index, 0, static_cast<int>(MaxSceneMeshes - 1)))
                return false;
            loaded.checkpointMesh = index[0];
        }
        else if (field == "player_script=Assets/Player.cs")
            loaded.managedPlayer = true;
        else if (field == "player_script=none")
            loaded.playerScriptRemoved = true;
        else if (field == "goal_script=Assets/Goal.cs")
            loaded.goalScript = GoalScript::Managed;
        else if (field == "goal_script=Assets/Goal.cpp")
            loaded.goalScript = GoalScript::Native;
        else if (field == "goal_script=none")
            loaded.goalScript = GoalScript::None;
        else if (field.starts_with("player_controls="))
        {
            std::array<int, 4> values{};
            if (!ParseComponents(field.substr(std::string_view("player_controls=").size()), values, 0, 300) ||
                values[0] < 25 || !IsPlayerKey(values[1]) || !IsPlayerKey(values[2]) || !IsPlayerKey(values[3]))
                return false;
            loaded.playerControls = {values[0], {values[1], values[2], values[3]}};
        }
        else if (!hasScale && field.starts_with(scaleKey))
        {
            std::array<int, 1> scale{};
            if (!ParseComponents(field.substr(scaleKey.size()), scale, MinMeshScale, MaxMeshScale))
                return false;
            loaded.meshScale = scale[0];
            hasScale = true;
        }
        else if (!hasRotation && field.starts_with(rotationKey))
        {
            std::array<int, 1> rotation{};
            if (!ParseComponents(field.substr(rotationKey.size()), rotation, -MaxMeshRotation, MaxMeshRotation))
                return false;
            loaded.meshRotation = rotation[0];
            hasRotation = true;
        }
        else if (!hasPlayer && field.starts_with(playerKey))
        {
            std::array<int, 1> player{};
            if (!ParseComponents(field.substr(playerKey.size()), player, 0, static_cast<int>(MaxSceneMeshes - 1)))
                return false;
            loaded.playerMesh = static_cast<size_t>(player[0]);
            hasPlayer = true;
        }
        else if (!hasGoal && field.starts_with(goalKey))
        {
            std::array<int, 1> goal{};
            if (!ParseComponents(field.substr(goalKey.size()), goal, -1, static_cast<int>(MaxSceneMeshes - 1)))
                return false;
            loaded.goalMesh = goal[0];
            hasGoal = true;
        }
        else if (!hasObstacles && field.starts_with(obstacleKey))
        {
            const auto value = field.substr(obstacleKey.size());
            const char* end = value.data() + value.size();
            const auto result = std::from_chars(value.data(), end, loaded.obstacleMask);
            if (result.ec != std::errc{} || result.ptr != end)
                return false;
            hasObstacles = true;
        }
        else if (!hasSpeed && field.starts_with(speedKey))
        {
            std::array<int, 1> speed{};
            if (!ParseComponents(field.substr(speedKey.size()), speed, 25, 300))
                return false;
            loaded.playerSpeedPercent = speed[0];
            hasSpeed = true;
        }
        else if (field.starts_with(nameKey))
        {
            const auto entry = field.substr(nameKey.size());
            const auto comma = entry.find(',');
            std::array<int, 1> index{};
            if (comma == entry.npos || !ParseComponents(entry.substr(0, comma), index, 0,
                    static_cast<int>(MaxSceneMeshes - 1)) || !names[index[0]].empty())
                return false;
            const auto utf8 = entry.substr(comma + 1);
            if (utf8.empty() || utf8.size() > MaxMeshNameLength * 4)
                return false;
            auto& name = names[index[0]];
            name.resize(MaxMeshNameLength);
            const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(),
                static_cast<int>(utf8.size()), name.data(), static_cast<int>(name.size()));
            if (length == 0)
                return false;
            name.resize(length);
            if (!IsValidMeshName(name))
                return false;
        }
        else if (field.starts_with(tintListKey) && tintList.empty() && field.size() > tintListKey.size())
            tintList = field.substr(tintListKey.size());
        else if ((field.starts_with(extraKey) || field.starts_with(quadKey)) &&
            loaded.extraMeshes.size() < MaxSceneMeshes - 1)
        {
            const bool quad = field.starts_with(quadKey);
            auto coordinates = field.substr(quad ? quadKey.size() : extraKey.size());
            int heightPercent = 100;
            if (quad && std::ranges::count(coordinates, ',') == 4)
            {
                const auto separator = coordinates.rfind(',');
                std::array<int, 1> height{};
                if (!ParseComponents(coordinates.substr(separator + 1), height, 5, 200))
                    return false;
                heightPercent = height[0];
                coordinates = coordinates.substr(0, separator);
            }
            std::array<int, 4> values{};
            if (!ParseComponents(coordinates, values,
                    -MaxMeshRotation, MaxMeshRotation) ||
                std::abs(values[0]) > MaxPositionPercent || std::abs(values[1]) > MaxPositionPercent ||
                values[2] < MinMeshScale || values[2] > MaxMeshScale)
                return false;
            loaded.extraMeshes.push_back({{values[0], values[1]}, values[2], values[3],
                quad ? MeshShape::Quad : MeshShape::Triangle});
            loaded.extraMeshes.back().heightPercent = heightPercent;
        }
        else
            return false;
    }
    if (!file.eof() || file.bad() || loaded.playerMesh > loaded.extraMeshes.size() ||
        (static_cast<std::uint64_t>(loaded.obstacleMask) >> (loaded.extraMeshes.size() + 1)) != 0)
        return false;
    for (size_t index = loaded.extraMeshes.size() + 1; index < loaded.componentScripts.size(); ++index)
        if (!loaded.componentScripts[index].empty())
            return false;
    if (loaded.goalMesh >= 0)
    {
        const auto goal = static_cast<size_t>(loaded.goalMesh);
        if (goal > loaded.extraMeshes.size() || goal == loaded.playerMesh ||
            (loaded.obstacleMask & (std::uint32_t{1} << goal)))
            return false;
    }

    // Colors are optional and follow draw order, including the original triangle.
    if (loaded.checkpointMesh >= 0 && (!loaded.platformer ||
        static_cast<size_t>(loaded.checkpointMesh) > loaded.extraMeshes.size() ||
        static_cast<size_t>(loaded.checkpointMesh) == loaded.playerMesh ||
        !(loaded.obstacleMask & (std::uint32_t{1} << loaded.checkpointMesh))))
        return false;
    if (!tintList.empty())
    {
        std::string_view remaining(tintList);
        for (size_t index = 0; index <= loaded.extraMeshes.size(); ++index)
        {
            const auto separator = remaining.find(',');
            if ((separator == remaining.npos) != (index == loaded.extraMeshes.size()))
                return false;
            std::array<int, 1> value{};
            if (!ParseComponents(remaining.substr(0, separator), value, 0, 0xFFFFFF))
                return false;
            auto& tint = index == 0 ? loaded.meshTint : loaded.extraMeshes[index - 1].tint;
            tint = static_cast<COLORREF>(value[0]);
            if (separator != remaining.npos)
                remaining.remove_prefix(separator + 1);
        }
    }

    loaded.meshName = std::move(names[0]);
    for (size_t index = 1; index < names.size(); ++index)
    {
        if (names[index].empty())
            continue;
        if (index > loaded.extraMeshes.size())
            return false;
        loaded.extraMeshes[index - 1].name = std::move(names[index]);
    }
    settings = std::move(loaded);
    return true;
}

bool SaveProject(const std::filesystem::path& path, const ProjectSettings& settings, bool replaceExisting)
{
    // Stage the complete file in the same directory before replacing the original.
    wchar_t tempPath[MAX_PATH]{};
    if (!GetTempFileNameW(path.parent_path().c_str(), L"hir", 0, tempPath))
    {
        LogWin32Error("Create temporary project file", GetLastError());
        return false;
    }

    std::ofstream file{std::filesystem::path(tempPath)};
    const char* renderer = settings.graphicsApi == GraphicsApi::Vulkan ? "vulkan" :
        settings.graphicsApi == GraphicsApi::OpenGL ? "opengl" :
        settings.graphicsApi == GraphicsApi::Direct3D12 ? "dx12" : "dx11";
    file << "hiro=1\nrenderer=" << renderer
         << "\nbackground_tint=" << settings.backgroundTint[0] << ',' << settings.backgroundTint[1]
         << ',' << settings.backgroundTint[2] << "\nmesh_position="
         << settings.meshPosition[0] << ',' << settings.meshPosition[1]
         << "\nmesh_scale=" << settings.meshScale << "\nmesh_rotation=" << settings.meshRotation << '\n';
    for (const auto& mesh : settings.extraMeshes)
    {
        file << (mesh.shape == MeshShape::Quad ? "quad=" : "mesh=")
             << mesh.position[0] << ',' << mesh.position[1] << ',' << mesh.scale << ',' << mesh.rotation;
        if (mesh.shape == MeshShape::Quad && mesh.heightPercent != 100)
            file << ',' << mesh.heightPercent;
        file << '\n';
    }
    file << "mesh_tints=" << settings.meshTint;
    for (const auto& mesh : settings.extraMeshes)
        file << ',' << mesh.tint;
    file << "\nplayer_mesh=" << settings.playerMesh << "\nobstacle_mask=" << settings.obstacleMask
         << "\ngoal_mesh=" << settings.goalMesh << "\nplayer_speed=" << settings.playerSpeedPercent << '\n';
    file << "camera=" << settings.camera.position[0] << ',' << settings.camera.position[1]
         << ',' << settings.camera.zoomPercent << '\n';
    if (settings.platformer)
        file << "movement=platformer\n";
    if (settings.amberGrove)
        file << "art=amber_grove\n";
    if (settings.checkpointMesh >= 0)
        file << "checkpoint_mesh=" << settings.checkpointMesh << '\n';
    for (size_t index = 0; index < settings.componentScripts.size(); ++index)
        for (const auto& script : settings.componentScripts[index])
            file << "component_script=" << index << ',' << script.file << ',' << script.value << '\n';
    if (settings.playerScriptRemoved)
        file << "player_script=none\n";
    else if (settings.managedPlayer)
        file << "player_script=Assets/Player.cs\n";
    if (settings.goalScript == GoalScript::Managed)
        file << "goal_script=Assets/Goal.cs\n";
    else if (settings.goalScript == GoalScript::Native)
        file << "goal_script=Assets/Goal.cpp\n";
    else if (settings.goalScript == GoalScript::None)
        file << "goal_script=none\n";
    if (settings.platformer)
        file << "player_controls=" << settings.playerControls.jumpHeightPercent << ','
             << settings.playerControls.keys[0] << ',' << settings.playerControls.keys[1] << ','
             << settings.playerControls.keys[2] << '\n';
    // The first comma separates the mesh index from the UTF-8 name.
    const auto writeName = [&](size_t index, const std::wstring& name)
    {
        if (name.empty())
            return;
        char utf8[MaxMeshNameLength * 4]{};
        const int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, name.data(),
            static_cast<int>(name.size()), utf8, sizeof(utf8), nullptr, nullptr);
        if (size <= 0)
        {
            file.setstate(std::ios::failbit);
            return;
        }
        file << "mesh_name=" << index << ',';
        file.write(utf8, size);
        file << '\n';
    };
    writeName(0, settings.meshName);
    for (size_t index = 0; index < settings.extraMeshes.size(); ++index)
        writeName(index + 1, settings.extraMeshes[index].name);
    file.close();
    if (!file)
    {
        LogError("Could not write the project file.");
        DeleteFileW(tempPath);
        return false;
    }

    const DWORD flags = MOVEFILE_WRITE_THROUGH | (replaceExisting ? MOVEFILE_REPLACE_EXISTING : 0);
    if (!MoveFileExW(tempPath, path.c_str(), flags))
    {
        LogWin32Error(replaceExisting ? "Replace project file" : "Create project file", GetLastError());
        DeleteFileW(tempPath);
        return false;
    }
    return true;
}

ClearColor ApplyBackgroundTint(ClearColor color, const std::array<int, 3>& tint)
{
    // Tint the gameplay output without changing its alpha or script state.
    for (size_t channel = 0; channel < tint.size(); ++channel)
    {
        const float scale = static_cast<float>(tint[channel]) / DefaultTintPercent;
        color[channel] = std::clamp(color[channel] * scale, 0.0f, 1.0f);
    }
    return color;
}

void ApplyCamera(SceneFrame& frame, const Camera2D& camera)
{
    // Project draw commands after gameplay so collision stays in world coordinates.
    const float zoom = camera.Zoom();
    for (auto& mesh : frame.meshes)
    {
        for (size_t axis = 0; axis < mesh.meshPosition.size(); ++axis)
            mesh.meshPosition[axis] = (mesh.meshPosition[axis] - camera.Center(axis)) * zoom;
        mesh.meshScale *= zoom;
    }
}

SceneFrame BuildSceneFrame(ClearColor color, const std::array<int, 3>& tint,
    const MeshSettings& primary, const std::vector<MeshSettings>& extraMeshes)
{
    SceneFrame frame{ApplyBackgroundTint(color, tint)};
    frame.meshes.reserve(extraMeshes.size() + 1);
    const auto append = [&](const MeshSettings& mesh)
    {
        frame.meshes.push_back({{mesh.position[0] / 100.0f, mesh.position[1] / 100.0f},
            mesh.scale / 100.0f, mesh.rotation * (std::numbers::pi_v<float> / 180.0f), mesh.shape,
            {GetRValue(mesh.tint) / 255.0f, GetGValue(mesh.tint) / 255.0f, GetBValue(mesh.tint) / 255.0f},
            mesh.heightPercent / 100.0f});
    };
    append(primary);
    for (const auto& mesh : extraMeshes)
        append(mesh);
    return frame;
}
}
