#pragma once

#include <filesystem>
#include <optional>

namespace Hiro
{
std::optional<std::filesystem::path> CurrentExecutable();
std::optional<std::filesystem::path> ExportGame(const std::filesystem::path& project,
    const std::filesystem::path& gameplayBinaries);
}
