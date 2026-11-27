#include "ProjectExport.h"
#include "Core/Log.h"

#include <fstream>

namespace Hiro
{
std::optional<std::filesystem::path> CurrentExecutable()
{
    std::wstring executable(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
    if (length == 0 || length >= executable.size())
    {
        LogWin32Error("Locate the game executable", GetLastError());
        return std::nullopt;
    }
    executable.resize(length);
    return std::filesystem::path(executable);
}

std::optional<std::filesystem::path> ExportGame(const std::filesystem::path& project,
    const std::filesystem::path& gameplayBinaries)
{
    namespace fs = std::filesystem;
    const auto executable = CurrentExecutable();
    if (!executable)
        return std::nullopt;
    const auto runtime = gameplayBinaries.empty() ? executable->parent_path() : gameplayBinaries;

    // Stage the package beside its destination so an interrupted export cannot expose a playable-looking bundle.
    const auto root = project.parent_path();
    const auto base = project.stem().wstring() + L"-Build";
    const auto destination = root / base;
    const auto staging = root / std::format(L".hiro-export-{}-{}", GetCurrentProcessId(), GetTickCount64());
    std::error_code error;
    if (!fs::create_directory(staging, error))
    {
        LogError("Could not create a temporary game export directory.");
        return std::nullopt;
    }

    try
    {
        fs::copy_file(*executable, staging / L"HIROEngine.exe");
        fs::copy_file(runtime / L"HiroNativePlayer.dll", staging / L"HiroNativePlayer.dll");
        fs::copy_file(project, staging / L"Game.hiro");
#ifdef HIRO_ENABLE_CSHARP
        fs::copy_file(executable->parent_path() / L"nethost.dll", staging / L"nethost.dll");
        fs::create_directory(staging / L"Managed");
        for (const auto* filename : {L"Hiro.Game.dll", L"Hiro.Game.deps.json", L"Hiro.Game.runtimeconfig.json"})
            fs::copy_file(runtime / L"Managed" / filename, staging / L"Managed" / filename);
#endif
        const auto assets = root / L"Assets";
        const DWORD attributes = GetFileAttributesW(assets.c_str());
        if (attributes != INVALID_FILE_ATTRIBUTES &&
            (attributes & FILE_ATTRIBUTE_DIRECTORY) && !(attributes & FILE_ATTRIBUTE_REPARSE_POINT))
        {
            fs::create_directory(staging / L"Assets");
            for (auto item = fs::recursive_directory_iterator(assets); item != fs::recursive_directory_iterator(); ++item)
            {
                const DWORD entry = GetFileAttributesW(item->path().c_str());
                if (entry == INVALID_FILE_ATTRIBUTES)
                    throw fs::filesystem_error("Read asset attributes", item->path(),
                        std::error_code(GetLastError(), std::system_category()));
                if (entry & FILE_ATTRIBUTE_REPARSE_POINT)
                {
                    item.disable_recursion_pending();
                    continue;
                }

                const auto target = staging / L"Assets" / item->path().lexically_relative(assets);
                if (entry & FILE_ATTRIBUTE_DIRECTORY)
                    fs::create_directory(target);
                else
                    fs::copy_file(item->path(), target);
            }
        }

        std::ofstream launcher(staging / L"Play.cmd");
        launcher << "@echo off\nstart \"\" \"%~dp0HIROEngine.exe\" --project \"%~dp0Game.hiro\"\n";
        launcher.close();
        if (!launcher)
            throw fs::filesystem_error("Write game launcher", std::make_error_code(std::errc::io_error));

        // Move without replacement. If the name is occupied, keep every previous export intact.
        for (int index = 1; index <= 1000; ++index)
        {
            const auto target = index == 1 ? destination : root / std::format(L"{}-{}", base, index);
            if (MoveFileExW(staging.c_str(), target.c_str(), MOVEFILE_WRITE_THROUGH))
                return target;
            const DWORD failure = GetLastError();
            if (failure != ERROR_ALREADY_EXISTS && failure != ERROR_FILE_EXISTS && !fs::exists(target))
                throw fs::filesystem_error("Finalize game export", target, std::error_code(failure, std::system_category()));
        }
        LogError("Could not find an available game export name.");
    }
    catch (const fs::filesystem_error& failure)
    {
        LogError(std::format("Could not export game: {} (error {}).", failure.code().message(),
            failure.code().value()).c_str());
    }

    // Roll back only the directory created by this operation.
    fs::remove_all(staging, error);
    if (error)
        LogError("Could not clean up the temporary game export directory.");
    return std::nullopt;
}
}
