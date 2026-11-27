#pragma once

#include "Renderer/Renderer.h"

#include <chrono>

namespace Hiro
{
class Application
{
public:
    ~Application();

    bool Initialize(HINSTANCE instance, const wchar_t* projectName, GraphicsApi api);
    void Show(int showCommand) const;
    bool IsMinimized() const;
    float ElapsedSeconds() const;
    bool Render(const ClearColor& color) const;
    bool TestPreviewControls();

private:
    using Clock = std::chrono::steady_clock;

    static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    bool CreateScenePanels();
    void UpdateBackgroundTint();
    ClearColor ApplyBackgroundTint(ClearColor color) const;
    bool SelectGraphicsApi(GraphicsApi api);
    void HandleCommand(UINT command);
    void UpdateTransport() const;

    HWND m_window = nullptr;
    HWND m_viewport = nullptr;
    HWND m_play = nullptr;
    HWND m_pause = nullptr;
    HWND m_stop = nullptr;
    std::array<HWND, 3> m_tintSliders{};
    std::array<HWND, 3> m_tintLabels{};
    std::array<float, 3> m_backgroundTint{1.0f, 1.0f, 1.0f};
    HMENU m_graphicsMenu = nullptr;
    HINSTANCE m_instance = nullptr;
    std::unique_ptr<RenderBackend> m_renderer;
    GraphicsApi m_api = GraphicsApi::Direct3D11;

    enum class Playback { Stopped, Playing, Paused };
    Playback m_playback = Playback::Stopped;
    Clock::time_point m_playStarted{};
    Clock::duration m_playedTime{};
};
}
