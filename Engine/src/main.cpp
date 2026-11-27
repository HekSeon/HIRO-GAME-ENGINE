#include <windows.h>
#include <shellapi.h>

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

#include "BackgroundScript.h"
#include "Core/Log.h"
#include "Renderer/Renderer.h"
#ifdef HIRO_ENABLE_CSHARP
#include "Scripting/ManagedGame.h"
#endif

namespace
{
constexpr wchar_t WindowClass[] = L"HiroEngineWindow";

using Hiro::GraphicsApi;

struct LaunchOptions
{
    GraphicsApi graphicsApi = GraphicsApi::Direct3D11;
    bool scriptSmokeTest = false;
    bool renderSmokeTest = false;
};

bool ReadProject(const std::filesystem::path& path, LaunchOptions& options)
{
    if (path.extension() != L".hiro")
        return false;

    std::ifstream file(path);
    std::string version;
    std::string renderer;
    if (!std::getline(file, version) || !std::getline(file, renderer))
        return false;

    // Some Windows editors prefix UTF-8 files with a byte order mark.
    if (version.starts_with("\xEF\xBB\xBF"))
        version.erase(0, 3);
    if (version != "hiro=1")
        return false;

    if (renderer == "renderer=dx11")
        options.graphicsApi = GraphicsApi::Direct3D11;
    else if (renderer == "renderer=dx12")
        options.graphicsApi = GraphicsApi::Direct3D12;
    else
        return false;

    std::string line;
    while (std::getline(file, line))
        if (!line.empty())
            return false;

    return file.eof() && !file.bad();
}

bool ReadOptions(int count, wchar_t** arguments, LaunchOptions& options)
{
    // Read project defaults first so command line overrides work in either order.
    for (int index = 1; index < count; ++index)
    {
        const std::wstring_view argument = arguments[index];
        if (argument == L"--project")
        {
            if (++index == count || !ReadProject(arguments[index], options))
            {
                Hiro::LogError("Expected a valid .hiro file after --project.");
                return false;
            }
        }
    }

    for (int index = 1; index < count; ++index)
    {
        const std::wstring_view argument = arguments[index];
        if (argument == L"--project")
            ++index;
        else if (argument == L"--dx11")
            options.graphicsApi = GraphicsApi::Direct3D11;
        else if (argument == L"--dx12")
            options.graphicsApi = GraphicsApi::Direct3D12;
        else if (argument == L"--script-smoke-test")
            options.scriptSmokeTest = true;
        else if (argument == L"--render-smoke-test")
            options.renderSmokeTest = true;
        else
        {
            Hiro::LogError("Unknown launch argument.");
            return false;
        }
    }
    return true;
}

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_DESTROY)
    {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

int RunEngine(HINSTANCE instance, int showCommand, const LaunchOptions& options)
{
#ifdef HIRO_ENABLE_CSHARP
    ManagedGame managedGame;
    if (!managedGame.Initialize())
    {
        Hiro::LogError("Could not load the HIRO C# gameplay assembly.");
        return 1;
    }
#endif

    const auto updateBackground = [&](float elapsedSeconds)
    {
        auto color = Hiro::Game::UpdateBackground(elapsedSeconds);
#ifdef HIRO_ENABLE_CSHARP
        color[2] = managedGame.Update(elapsedSeconds);
#endif
        return color;
    };

    if (options.scriptSmokeTest)
    {
        const auto first = updateBackground(0.0f);
        const auto next = updateBackground(1.0f);
        const bool nativeChanged = next[0] > first[0];
#ifdef HIRO_ENABLE_CSHARP
        const bool managedChanged = std::abs(first[2] - 0.40f) < 0.0001f && next[2] < first[2];
        const bool passed = nativeChanged && managedChanged;
#else
        const bool passed = nativeChanged;
#endif
        if (!passed)
            Hiro::LogError("Gameplay smoke test did not produce the expected color change.");
        return passed ? 0 : 1;
    }

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = WindowProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.lpszClassName = WindowClass;
    if (!RegisterClassExW(&windowClass))
    {
        Hiro::LogWin32Error("RegisterClassExW", GetLastError());
        return 1;
    }

    const bool useDirect3D12 = options.graphicsApi == GraphicsApi::Direct3D12;
    const wchar_t* title = useDirect3D12 ? L"HIRO Engine | DirectX 12" : L"HIRO Engine | DirectX 11";
    // Both backends use a fixed back buffer until they can recreate it on resize.
    const HWND window = CreateWindowExW(0, WindowClass, title,
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 1280, 720, nullptr, nullptr, instance, nullptr);
    if (!window)
    {
        Hiro::LogWin32Error("CreateWindowExW", GetLastError());
        return 1;
    }

    auto renderer = Hiro::CreateRenderer(options.graphicsApi, window);
    if (!renderer)
    {
        Hiro::LogError(useDirect3D12 ? "Could not initialize DirectX 12." : "Could not initialize DirectX 11.");
        DestroyWindow(window);
        return 1;
    }

    Hiro::LogInfo(useDirect3D12 ? "DirectX 12 renderer ready." : "DirectX 11 renderer ready.");

    if (options.renderSmokeTest)
    {
        const bool rendered = renderer->Render(updateBackground(0.0f)) &&
            renderer->Render(updateBackground(1.0f));
        renderer.reset();
        DestroyWindow(window);
        return rendered ? 0 : 1;
    }

    ShowWindow(window, showCommand);
    const auto startedAt = std::chrono::steady_clock::now();
    while (true)
    {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
        {
            if (message.message == WM_QUIT)
                return static_cast<int>(message.wParam);
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }

        if (IsIconic(window))
        {
            WaitMessage();
            continue;
        }

        const auto elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - startedAt);
        if (!renderer->Render(updateBackground(elapsed.count())))
        {
            Hiro::LogError("The graphics backend failed to render a frame.");
            renderer.reset();
            DestroyWindow(window);
            return 1;
        }
    }
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand)
{
    Hiro::InitializeConsole();

    int count = 0;
    wchar_t** arguments = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!arguments)
    {
        Hiro::LogWin32Error("CommandLineToArgvW", GetLastError());
        return 1;
    }

    LaunchOptions options;
    const bool validOptions = ReadOptions(count, arguments, options);
    LocalFree(arguments);
    if (!validOptions)
    {
        Hiro::LogInfo("Usage: DX11Engine [--project <file.hiro>] [--dx11 | --dx12]");
        return 1;
    }

    return RunEngine(instance, showCommand, options);
}
