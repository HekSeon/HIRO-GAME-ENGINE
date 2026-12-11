#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>

#include <chrono>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string_view>

#include "Player.h"
#include "Scripting/NativePlayerModule.h"
#include "Core/App/ProjectExport.h"
#include "Core/App/Application.h"
#include "Core/App/SceneCollision.h"
#include "Core/Windows/KeyboardInput.h"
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
    Hiro::ProjectSettings project;
    std::filesystem::path projectPath;
    std::filesystem::path gameplayDirectory;
    bool editor = false;
    bool playOnStart = false;
    bool scriptSmokeTest = false;
    bool renderSmokeTest = false;
};

bool ReadOptions(int count, wchar_t** arguments, LaunchOptions& options)
{
    // Read project defaults first so command line overrides work in either order.
    for (int index = 1; index < count; ++index)
    {
        const std::wstring_view argument = arguments[index];
        if (argument == L"--project")
        {
            std::error_code error;
            if (++index < count)
                options.projectPath = std::filesystem::absolute(arguments[index], error);
            if (index == count || error || !Hiro::LoadProject(options.projectPath, options.project))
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
        else if (argument == L"--gameplay-dir")
        {
            std::error_code error;
            if (++index == count)
            {
                Hiro::LogError("Expected a directory after --gameplay-dir.");
                return false;
            }
            options.gameplayDirectory = std::filesystem::absolute(arguments[index], error);
            if (error || !std::filesystem::is_directory(options.gameplayDirectory, error))
            {
                Hiro::LogError("Could not open the gameplay directory.");
                return false;
            }
        }
        else if (argument == L"--dx11")
            options.project.graphicsApi = GraphicsApi::Direct3D11;
        else if (argument == L"--dx12")
            options.project.graphicsApi = GraphicsApi::Direct3D12;
        else if (argument == L"--opengl")
            options.project.graphicsApi = GraphicsApi::OpenGL;
        else if (argument == L"--vulkan")
            options.project.graphicsApi = GraphicsApi::Vulkan;
        else if (argument == L"--editor")
            options.editor = true;
        else if (argument == L"--play-on-start")
            options.playOnStart = true;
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

bool ChooseStartupProject(const std::filesystem::path& directory, LaunchOptions& options)
{
    std::wstring filename(32768, L'\0');
    const auto sample = directory / L"Sample.hero";
    std::error_code error;
    if (std::filesystem::is_regular_file(sample, error) && sample.native().size() < filename.size())
        std::ranges::copy(sample.native(), filename.begin());
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.lpstrFilter = L"Hiro Projeleri (*.hiro; *.hero)\0*.hiro;*.hero\0";
    dialog.lpstrTitle = L"Proje se\u00E7in";
    dialog.lpstrFile = filename.data();
    dialog.nMaxFile = static_cast<DWORD>(filename.size());
    dialog.lpstrInitialDir = directory.c_str();
    dialog.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
    for (;;)
    {
        if (!GetOpenFileNameW(&dialog))
        {
            if (const auto error = CommDlgExtendedError())
                Hiro::LogWin32Error("Open the project picker", error);
            return false;
        }
        options.projectPath = filename.c_str();
        if (Hiro::LoadProject(options.projectPath, options.project))
        {
            options.editor = true;
            return true;
        }
        MessageBoxW(nullptr, L"Ge\u00E7erli bir .hiro veya .hero projesi se\u00E7in.", L"Hiro", MB_OK | MB_ICONERROR);
        filename.front() = L'\0';
    }
}

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_ACTIVATE && LOWORD(wParam) == WA_INACTIVE)
        Hiro::GameplayKeyboard.Clear();
    if (message == WM_CLOSE || message == WM_DESTROY)
    {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

template<typename IsEditorMinimized, typename RenderFrame>
int RunFrames(IsEditorMinimized isMinimized, RenderFrame renderFrame, Hiro::Application* editor = nullptr)
{
    while (true)
    {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
        {
            if (message.message == WM_QUIT)
                return static_cast<int>(message.wParam);
            if (editor && editor->TranslateShortcut(message))
                continue;
            if ((!editor || (editor->IsPlaying() && !editor->HasPlayerFieldFocus())) &&
                Hiro::GameplayKeyboard.Handle(message))
                continue;
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }

        if (isMinimized())
        {
            WaitMessage();
            continue;
        }

        if (!renderFrame())
        {
            Hiro::LogError("The graphics backend failed to render a frame.");
            return 1;
        }
    }
}

int RunEngine(HINSTANCE instance, int showCommand, const LaunchOptions& options)
{
    Hiro::NativePlayerModule nativePlayer;
    const auto executable = Hiro::CurrentExecutable();
    if (!executable)
        return 1;
    const bool useBuiltModules = !options.gameplayDirectory.empty();
    // Standalone play uses a private DLL copy so subsequent editor builds can still write the cache.
    if (useBuiltModules ? !nativePlayer.Reload(options.gameplayDirectory / L"HiroNativePlayer.dll") :
        !nativePlayer.Load(executable->parent_path() / L"HiroNativePlayer.dll"))
        return 1;
#ifdef HIRO_ENABLE_CSHARP
    ManagedGame managedGame;
    if (!managedGame.Initialize() ||
        (useBuiltModules && !managedGame.Reload(options.gameplayDirectory / L"Managed/Hiro.Game.dll")))
    {
        Hiro::LogError("Could not load the HIRO C# gameplay assembly.");
        return 1;
    }
#endif

    const auto updateBackground = [&](float elapsedSeconds)
    {
        auto color = nativePlayer.UpdateBackground(elapsedSeconds);
#ifdef HIRO_ENABLE_CSHARP
        color[2] = managedGame.Update(elapsedSeconds);
#endif
        return color;
    };

    const auto updateCamera = [&](Hiro::Camera2D camera, float elapsedSeconds)
    {
        nativePlayer.UpdateCamera(camera, elapsedSeconds);
#ifdef HIRO_ENABLE_CSHARP
        managedGame.UpdateCamera(camera, elapsedSeconds);
#endif
        for (auto& axis : camera.position)
            axis = std::clamp(axis, -Hiro::Camera2D::CenterLimit, Hiro::Camera2D::CenterLimit);
        camera.zoomPercent = std::clamp(camera.zoomPercent, Hiro::Camera2D::MinZoom, Hiro::Camera2D::MaxZoom);
        return camera;
    };

    const auto advanceMovement = [&](std::array<float, 2> offset, float horizontal, float vertical, float delta)
    {
        offset[0] = nativePlayer.MoveHorizontal(offset[0], horizontal, delta);
#ifdef HIRO_ENABLE_CSHARP
        offset[1] = managedGame.MoveVertical(offset[1], vertical, delta);
#else
        offset[1] = nativePlayer.MoveHorizontal(offset[1], vertical, delta);
#endif
        return offset;
    };
    const auto beginComponents = [&](const Hiro::SceneScripts& scripts)
    {
        for (unsigned index = 0; index < scripts.size(); ++index)
        {
            for (const auto& [file, value] : scripts[index])
            {
                const auto separator = file.rfind('/');
                const auto start = separator == file.npos ? 0 : separator + 1;
                const auto name = file.substr(start, file.rfind('.') - start);
                bool started = false;
                if (file.ends_with(".cpp"))
                    started = nativePlayer.BeginComponent(name, index, value);
#ifdef HIRO_ENABLE_CSHARP
                else
                    started = managedGame.BeginComponent(std::wstring(name.begin(), name.end()).c_str(), index, value);
#endif
                if (!started)
                    Hiro::LogWarning(std::format("Could not start component {} on object {}.", file, index).c_str());
            }
        }
    };
    std::array<float, 2> offset{};
    float previousElapsed = 0.0f;
    float platformerVerticalSpeed = 0.0f;
    bool jumpHeld = false;
    bool reachedGoal = false;
    std::optional<std::array<float, 2>> checkpointSpawn;
    const auto resetMovement = [&]
    {
        offset = {};
        reachedGoal = false;
        checkpointSpawn.reset();
        previousElapsed = 0.0f;
        platformerVerticalSpeed = 0.0f;
        jumpHeld = false;
        Hiro::GameplayKeyboard.Clear();
    };
    const auto updateMovement = [&](float elapsed, bool focused, float speed, bool platformer, [[maybe_unused]] bool managedPlayer,
        bool hasPlayerScript, Hiro::GoalScript goalScript, const Hiro::PlayerControls& controls,
        const auto& resolve, const auto& atGoal, const auto& atCheckpoint, const auto& atWorldFloor)
    {
        if (elapsed == 0.0f || elapsed < previousElapsed)
        {
            resetMovement();
        }
        const float delta = std::clamp(elapsed - previousElapsed, 0.0f, 0.05f);
        previousElapsed = elapsed;
        if (focused && delta > 0.0f && !reachedGoal)
        {
            const auto [horizontal, vertical] = Hiro::GameplayKeyboard.Direction();
            if (platformer && hasPlayerScript)
            {
                // The engine owns contact detection; the assigned script supplies movement and jump velocities.
                const auto& keys = Hiro::GameplayKeyboard;
                const auto& bindings = controls.keys;
                const bool left = bindings[0] ? keys.IsDown(bindings[0]) : keys.IsDown(VK_LEFT) || keys.IsDown('A');
                const bool right = bindings[1] ? keys.IsDown(bindings[1]) : keys.IsDown(VK_RIGHT) || keys.IsDown('D');
                const bool jump = bindings[2] ? keys.IsDown(bindings[2]) : keys.JumpPressed();
                const float direction = static_cast<float>(right) - static_cast<float>(left);
                const std::array footProbe{offset[0], offset[1] - 0.001f};
                const bool startJump = jump && !jumpHeld && resolve(offset, footProbe)[1] > footProbe[1];
                // Jump height scales with the square of the initial speed.
                const float jumpSpeed = startJump ? 1.65f * std::sqrt(controls.jumpHeightPercent / 100.0f) : 0.0f;
                jumpHeld = jump;
#ifdef HIRO_ENABLE_CSHARP
                const auto step = managedPlayer ?
                    managedGame.UpdatePlayer(direction, jumpSpeed, delta, speed, platformerVerticalSpeed) :
                    nativePlayer.Update(direction, jumpSpeed, delta, speed, platformerVerticalSpeed);
#else
                const auto step = nativePlayer.Update(direction, jumpSpeed, delta, speed, platformerVerticalSpeed);
#endif
                const std::array desired{offset[0] + step.horizontalOffset, offset[1] + step.verticalSpeed * delta};
                offset = resolve(offset, desired);
                platformerVerticalSpeed = offset[1] == desired[1] ? step.verticalSpeed : 0.0f;
                if (!checkpointSpawn && platformerVerticalSpeed <= 0.0f)
                {
                    checkpointSpawn = atCheckpoint(offset);
                    if (checkpointSpawn)
                        Hiro::LogInfo("Checkpoint reached.");
                }
                if (checkpointSpawn && offset[1] < (*checkpointSpawn)[1] - 0.002f && atWorldFloor(offset[1]))
                {
                    offset = *checkpointSpawn;
                    platformerVerticalSpeed = 0.0f;
                    Hiro::LogInfo("Respawned at checkpoint.");
                }
            }
            else if (!platformer)
                offset = resolve(offset, advanceMovement(offset, horizontal, vertical, delta * speed));
            if (atGoal(offset))
            {
                reachedGoal = true;
                if (!platformer)
                    Hiro::LogInfo("Goal reached!");
#ifdef HIRO_ENABLE_CSHARP
                else if (goalScript == Hiro::GoalScript::Managed ||
                    (goalScript == Hiro::GoalScript::FollowPlayer && managedPlayer))
                    managedGame.OnGoalReached();
#endif
                else if (goalScript != Hiro::GoalScript::None)
                    nativePlayer.OnGoalReached();
            }
        }
        return offset;
    };

    if (options.scriptSmokeTest)
    {
        const auto first = updateBackground(0.0f);
        const auto next = updateBackground(1.0f);
        const auto moved = advanceMovement({}, 1.0f, -1.0f, 0.25f);
        const auto nativeStep = nativePlayer.Update(1.0f, 1.65f, 0.25f, 1.0f, 0.0f);
        const bool nativeChanged = next[0] > first[0] && std::abs(moved[0] - 0.20f) < 0.0001f &&
            std::abs(nativeStep.horizontalOffset - 0.20f) < 0.0001f &&
            std::abs(nativeStep.verticalSpeed - 0.70f) < 0.0001f;
        const bool verticalChanged = std::abs(moved[1] + 0.20f) < 0.0001f;
        bool groveCompleted = true;
        if (options.project.amberGrove && options.project.checkpointMesh >= 0 && options.project.goalMesh >= 0)
        {
            const auto& project = options.project;
            const Hiro::MeshSettings playerMesh{project.meshPosition, project.meshScale, project.meshRotation};
            const auto scene = Hiro::BuildSceneFrame({}, project.backgroundTint, playerMesh, project.extraMeshes);
            const float startX = scene.meshes[project.playerMesh].meshPosition[0];
            const float checkpointX = scene.meshes[project.checkpointMesh].meshPosition[0] - startX;
            const float goalX = scene.meshes[project.goalMesh].meshPosition[0] - startX;
            std::array<float, 2> position{};
            float verticalSpeed = 0.0f;
            bool checkpointReached = false;
            bool goalReached = false;
            const auto move = [&](float target, float jump)
            {
                constexpr float delta = 1.0f / 120.0f;
                const float right = position[0] + 0.004f < target ? 1.0f : 0.0f;
                const auto step = nativePlayer.Update(right, jump, delta, 1.0f, verticalSpeed);
                const std::array desired{position[0] + step.horizontalOffset,
                    position[1] + step.verticalSpeed * delta};
                position = Hiro::ResolveSceneMovement(scene, project.playerMesh, project.obstacleMask, position, desired);
                verticalSpeed = position[1] == desired[1] ? step.verticalSpeed : 0.0f;
            };
            // Walk to the edge, cross to the checkpoint, then jump toward the goal.
            for (int tick = 0; tick < 28; ++tick)
                move(0.17f, 0.0f);
            for (int tick = 0; tick < 150 && !checkpointReached; ++tick)
            {
                move(checkpointX, tick == 0 ? 1.65f : 0.0f);
                checkpointReached = verticalSpeed <= 0.0f &&
                    Hiro::TouchCheckpoint(scene, project.playerMesh, project.checkpointMesh, position).has_value();
            }
            if (checkpointReached)
                for (int tick = 0; tick < 24; ++tick)
                    move(checkpointX + 0.15f, 0.0f);
            for (int tick = 0; tick < 150 && checkpointReached && !goalReached; ++tick)
            {
                move(goalX, tick == 0 ? 1.65f : 0.0f);
                goalReached = Hiro::ReachedSceneGoal(scene, project.playerMesh, project.goalMesh, position);
            }
            groveCompleted = checkpointReached && goalReached;
            if (!groveCompleted)
                Hiro::LogError("Amber Grove's jump route did not reach the checkpoint and goal.");
        }
#ifdef HIRO_ENABLE_CSHARP
        const bool managedChanged = std::abs(first[2] - 0.40f) < 0.0001f && next[2] < first[2];
        const bool passed = nativeChanged && managedChanged && verticalChanged && groveCompleted;
#else
        const bool passed = nativeChanged && verticalChanged && groveCompleted;
#endif
        if (!passed)
            Hiro::LogError("Gameplay smoke test did not produce the expected color and movement.");
        return passed ? 0 : 1;
    }

    if (options.editor)
    {
        Hiro::Application editor;
        ManagedGame* managedPreview = nullptr;
#ifdef HIRO_ENABLE_CSHARP
        managedPreview = &managedGame;
#endif
        if (!editor.Initialize(instance, options.projectPath, options.project, nativePlayer, managedPreview))
            return 1;

        if (options.renderSmokeTest)
        {
            const auto camera = updateCamera(editor.ProjectCamera(), 0.0f);
            return editor.Render(updateBackground(0.0f), advanceMovement({}, 1.0f, 1.0f, 0.25f), &camera) &&
                editor.TestPreviewControls() ? 0 : 1;
        }

        editor.Show(showCommand);
        if (options.playOnStart)
            editor.StartReloadedPreview();
        bool componentsStarted = false;
        return RunFrames([&] { return editor.IsEditorMinimized(); },
            [&]
            {
                if (Hiro::GameplayKeyboard.TakeRestart())
                {
                    editor.RestartPreview();
                    resetMovement();
                    componentsStarted = false;
                }
                if (!editor.IsPreviewActive())
                    componentsStarted = false;
                if (editor.IsPlaying() && !componentsStarted)
                {
                    beginComponents(editor.ComponentScripts());
                    componentsStarted = true;
                }
                const float elapsed = editor.ElapsedSeconds();
                const auto movement = updateMovement(elapsed, editor.IsPlaying(), editor.PlayerSpeedMultiplier(),
                    editor.IsPlatformer(), editor.UsesManagedPlayer(), editor.HasPlayerScript(),
                    editor.GoalScriptBinding(), editor.PlatformerControls(),
                    [&](const auto& current, const auto& desired) { return editor.ResolveMovement(current, desired); },
                    [&](const auto& position) { return editor.HasReachedGoal(position); },
                    [&](const auto& position) { return editor.CheckpointAt(position); },
                    [&](float verticalOffset) { return editor.IsAtWorldFloor(verticalOffset); });
                editor.ShowGoalResult(reachedGoal);
                const auto camera = editor.IsPreviewActive() ?
                    updateCamera(editor.ProjectCamera(), elapsed) : editor.ProjectCamera();
                return editor.Render(updateBackground(elapsed), movement, &camera);
            }, &editor);
    }

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.style = options.project.graphicsApi == GraphicsApi::OpenGL ? CS_OWNDC : 0;
    windowClass.lpfnWndProc = WindowProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.lpszClassName = WindowClass;
    if (!RegisterClassExW(&windowClass))
    {
        Hiro::LogWin32Error("RegisterClassExW", GetLastError());
        return 1;
    }

    const bool useDirect3D12 = options.project.graphicsApi == GraphicsApi::Direct3D12;
    const bool useOpenGL = options.project.graphicsApi == GraphicsApi::OpenGL;
    const bool useVulkan = options.project.graphicsApi == GraphicsApi::Vulkan;
    const wchar_t* title = useVulkan ? L"HIRO Engine | Vulkan" : useOpenGL ? L"HIRO Engine | OpenGL" :
        useDirect3D12 ? L"HIRO Engine | DirectX 12" : L"HIRO Engine | DirectX 11";
    const HWND window = CreateWindowExW(0, WindowClass, title,
        WS_OVERLAPPEDWINDOW | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 1280, 720, nullptr, nullptr, instance, nullptr);
    if (!window)
    {
        Hiro::LogWin32Error("CreateWindowExW", GetLastError());
        return 1;
    }

    auto renderer = Hiro::CreateRenderer(options.project.graphicsApi, window);
    if (!renderer)
    {
        Hiro::LogError(useVulkan ? "Could not initialize Vulkan." : useOpenGL ? "Could not initialize OpenGL." :
            useDirect3D12 ? "Could not initialize DirectX 12." : "Could not initialize DirectX 11.");
        DestroyWindow(window);
        return 1;
    }

    Hiro::LogInfo(useVulkan ? "Vulkan renderer ready." : useOpenGL ? "OpenGL renderer ready." :
        useDirect3D12 ? "DirectX 12 renderer ready." : "DirectX 11 renderer ready.");

    const Hiro::MeshSettings primary{options.project.meshPosition, options.project.meshScale,
        options.project.meshRotation, Hiro::MeshShape::Triangle, options.project.meshTint};
    const auto collisionScene = Hiro::BuildSceneFrame({}, options.project.backgroundTint, primary, options.project.extraMeshes);
    const auto resolve = [&](const auto& current, const auto& desired)
    {
        return Hiro::ResolveSceneMovement(collisionScene, options.project.playerMesh,
            options.project.obstacleMask, current, desired);
    };
    const auto renderProject = [&](float elapsedSeconds, const std::array<float, 2>& movement)
    {
        RECT client{};
        if (!GetClientRect(window, &client))
            return false;
        if (client.right == 0 || client.bottom == 0)
            return true;
        if (!renderer->Resize(client.right, client.bottom))
            return false;

        auto frame = Hiro::BuildSceneFrame(
            updateBackground(elapsedSeconds), options.project.backgroundTint,
            primary, options.project.extraMeshes);
        for (size_t axis = 0; axis < movement.size(); ++axis)
            frame.meshes[options.project.playerMesh].meshPosition[axis] += movement[axis];
        const auto camera = updateCamera(options.project.camera, elapsedSeconds);
        Hiro::ApplyCamera(frame, camera);
        if (options.project.amberGrove)
            Hiro::DrawAmberGrove(frame, camera, frame.meshes.size(), options.project.playerMesh,
                options.project.obstacleMask, options.project.goalMesh, options.project.checkpointMesh,
                options.projectPath.empty() ? std::filesystem::path{} : options.projectPath.parent_path() / L"Assets");
        return renderer->Render(frame);
    };

    if (options.renderSmokeTest)
    {
        const bool rendered = renderProject(0.0f, {}) && renderProject(1.0f, advanceMovement({}, 1.0f, 1.0f, 0.25f));
        renderer.reset();
        DestroyWindow(window);
        return rendered ? 0 : 1;
    }

    ShowWindow(window, showCommand);
    beginComponents(options.project.componentScripts);
    auto startedAt = std::chrono::steady_clock::now();
    bool resultShown = false;
    const int result = RunFrames([&] { return IsIconic(window) != FALSE; }, [&]
    {
        if (Hiro::GameplayKeyboard.TakeRestart())
        {
            startedAt = std::chrono::steady_clock::now();
            resetMovement();
            beginComponents(options.project.componentScripts);
        }
        const auto elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - startedAt);
        const auto movement = updateMovement(elapsed.count(), true, options.project.playerSpeedPercent / 100.0f,
            options.project.platformer, options.project.managedPlayer, !options.project.playerScriptRemoved,
            options.project.goalScript, options.project.playerControls,
            resolve, [&](const auto& position)
        {
            return Hiro::ReachedSceneGoal(collisionScene, options.project.playerMesh, options.project.goalMesh, position);
        }, [&](const auto& position)
        {
            return Hiro::TouchCheckpoint(collisionScene, options.project.playerMesh, options.project.checkpointMesh, position);
        }, [&](float verticalOffset)
        {
            return Hiro::GetMeshBounds(collisionScene.meshes[options.project.playerMesh]).low[1] + verticalOffset <= -0.999f;
        });
        if (resultShown != reachedGoal)
        {
            resultShown = reachedGoal;
            SetWindowTextW(window, reachedGoal ? L"HIRO Engine | Goal reached! Press R to restart" : title);
        }
        return renderProject(elapsed.count(), movement);
    });
    renderer.reset();
    if (IsWindow(window))
        DestroyWindow(window);
    return result;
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
        Hiro::LogInfo("Usage: HIROEngine [--editor] [--project <file.hiro>] [--dx11 | --dx12 | --opengl | --vulkan]");
        return 1;
    }

    if (count == 1)
    {
        const auto executable = Hiro::CurrentExecutable();
        if (!executable)
            return 1;
        const auto directory = executable->parent_path() / L"Projects" / L"SamplePlatformer";
        if (_wcsicmp(executable->filename().c_str(), L"HiroSample.exe") == 0)
        {
            options.projectPath = directory / L"Sample.hero";
            if (!Hiro::LoadProject(options.projectPath, options.project))
            {
                MessageBoxW(nullptr, L"Sample.hero a\u00E7\u0131lamad\u0131.", L"Hiro Sample", MB_OK | MB_ICONERROR);
                return 1;
            }
        }
        else if (!ChooseStartupProject(directory, options))
            return 0;
    }
    return RunEngine(instance, showCommand, options);
}
