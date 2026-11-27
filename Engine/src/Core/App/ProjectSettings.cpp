#include "ProjectSettings.h"
#include "Core/Log.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <string>
#include <string_view>

namespace Hiro
{
namespace
{
bool ParseTint(std::string_view text, std::array<int, 3>& tint)
{
    for (size_t channel = 0; channel < tint.size(); ++channel)
    {
        const auto comma = text.find(',');
        if ((comma == text.npos) != (channel == tint.size() - 1))
            return false;

        const auto component = text.substr(0, comma);
        const char* end = component.data() + component.size();
        const auto result = std::from_chars(component.data(), end, tint[channel]);
        if (result.ec != std::errc{} || result.ptr != end ||
            tint[channel] < 0 || tint[channel] > MaxTintPercent)
            return false;

        if (comma != text.npos)
            text.remove_prefix(comma + 1);
    }
    return true;
}
}

bool LoadProject(const std::filesystem::path& path, ProjectSettings& settings)
{
    if (path.extension() != L".hiro")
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
    else
        return false;

    // The tint entry is optional so existing version 1 projects retain their original colors.
    constexpr std::string_view prefix = "background_tint=";
    bool hasTint = false;
    std::string line;
    while (std::getline(file, line))
    {
        if (line.empty())
            continue;
        if (hasTint || !line.starts_with(prefix) ||
            !ParseTint(std::string_view(line).substr(prefix.size()), loaded.backgroundTint))
            return false;
        hasTint = true;
    }
    if (!file.eof() || file.bad())
        return false;

    settings = loaded;
    return true;
}

bool SaveProject(const std::filesystem::path& path, const ProjectSettings& settings)
{
    // Stage the complete file in the same directory before replacing the original.
    wchar_t tempPath[MAX_PATH]{};
    if (!GetTempFileNameW(path.parent_path().c_str(), L"hir", 0, tempPath))
    {
        LogWin32Error("Create temporary project file", GetLastError());
        return false;
    }

    std::ofstream file{std::filesystem::path(tempPath)};
    file << "hiro=1\nrenderer=" << (settings.graphicsApi == GraphicsApi::Direct3D11 ? "dx11" : "dx12")
         << "\nbackground_tint=" << settings.backgroundTint[0] << ',' << settings.backgroundTint[1]
         << ',' << settings.backgroundTint[2] << '\n';
    file.close();
    if (!file)
    {
        LogError("Could not write the project file.");
        DeleteFileW(tempPath);
        return false;
    }

    if (!MoveFileExW(tempPath, path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        LogWin32Error("Replace project file", GetLastError());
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
}
