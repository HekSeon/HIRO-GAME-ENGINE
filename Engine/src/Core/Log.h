#pragma once

#include <windows.h>
#include <io.h>

#include <cstdio>
#include <format>
#include <mutex>

namespace Hiro
{
inline void InitializeConsole()
{
    const bool hasOutput = _fileno(stdout) >= 0;
    const bool hasErrors = _fileno(stderr) >= 0;
    if (hasOutput && hasErrors)
        return;

    if (!AttachConsole(ATTACH_PARENT_PROCESS) && GetLastError() != ERROR_ACCESS_DENIED &&
        !AllocConsole())
        return;

    // Keep any streams inherited from CMD, including file redirections.
    FILE* stream = nullptr;
    if (!hasOutput)
        freopen_s(&stream, "CONOUT$", "w", stdout);

    // Reading the current screen attributes requires a readable console handle.
    if (!hasErrors)
        freopen_s(&stream, "CONOUT$", "w+", stderr);
}

namespace Detail
{
inline std::mutex LogMutex;
}

inline void LogInfo(const char* message)
{
    const std::lock_guard lock(Detail::LogMutex);
    std::fprintf(stdout, "[INFO] %s\n", message);
    std::fflush(stdout);
}

inline void LogError(const char* message)
{
    const std::lock_guard lock(Detail::LogMutex);
    const int descriptor = _fileno(stderr);
    const HANDLE console = descriptor >= 0
        ? reinterpret_cast<HANDLE>(_get_osfhandle(descriptor))
        : INVALID_HANDLE_VALUE;
    CONSOLE_SCREEN_BUFFER_INFO previous{};
    // Files and pipes receive plain text. Restore the console attributes after each error.
    const bool colored = GetConsoleScreenBufferInfo(console, &previous) &&
        SetConsoleTextAttribute(console, static_cast<WORD>(
            (previous.wAttributes & ~(FOREGROUND_RED | FOREGROUND_GREEN |
                FOREGROUND_BLUE | FOREGROUND_INTENSITY)) | FOREGROUND_RED | FOREGROUND_INTENSITY));

    std::fprintf(stderr, "[ERROR] %s\n", message);
    std::fflush(stderr);
    if (colored)
        SetConsoleTextAttribute(console, previous.wAttributes);
}

inline bool CheckHResult(const char* operation, HRESULT result)
{
    if (SUCCEEDED(result))
        return true;

    LogError(std::format("{} | HRESULT = 0x{:08X}", operation,
        static_cast<unsigned long>(result)).c_str());
    return false;
}

inline void LogWin32Error(const char* operation, DWORD error)
{
    LogError(std::format("{} | Win32 = {}", operation, error).c_str());
}
}
