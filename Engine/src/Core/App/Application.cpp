#include "Application.h"
#include "Core/Log.h"

#include <string>

namespace Hiro
{
namespace
{
constexpr wchar_t EditorClass[] = L"HiroEditorWindow";
constexpr int ViewportWidth = 1024;
constexpr int ViewportHeight = 576;
constexpr int ToolbarHeight = 42;
enum Command : UINT { Play = 100, Pause, Stop, SelectDx11, SelectDx12, Exit };
}

Application::~Application()
{
    m_renderer.reset();
    if (m_window)
        DestroyWindow(m_window);
}

bool Application::Initialize(HINSTANCE instance, const wchar_t* projectName, GraphicsApi api)
{
    m_instance = instance;
    WNDCLASSW windowClass{};
    windowClass.hInstance = instance;
    windowClass.lpfnWndProc = WindowProc;
    windowClass.lpszClassName = EditorClass;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    if (!RegisterClassW(&windowClass))
    {
        LogWin32Error("RegisterClassW (editor)", GetLastError());
        return false;
    }

    constexpr DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    RECT bounds{0, 0, ViewportWidth, ViewportHeight + ToolbarHeight};
    AdjustWindowRect(&bounds, style, TRUE);
    const std::wstring title = std::wstring(L"Hiro | ") + projectName;
    m_window = CreateWindowExW(0, EditorClass, title.c_str(), style, CW_USEDEFAULT, CW_USEDEFAULT,
        bounds.right - bounds.left, bounds.bottom - bounds.top, nullptr, nullptr, instance, this);
    if (!m_window)
    {
        LogWin32Error("CreateWindowExW (editor)", GetLastError());
        return false;
    }

    const HMENU menu = CreateMenu();
    const HMENU file = CreatePopupMenu();
    const HMENU edit = CreatePopupMenu();
    const HMENU settings = CreatePopupMenu();
    const HMENU graphics = CreatePopupMenu();
    if (!menu || !file || !edit || !settings || !graphics)
    {
        for (const HMENU handle : {menu, file, edit, settings, graphics})
            if (handle)
                DestroyMenu(handle);
        LogError("Could not create the editor menus.");
        return false;
    }

    AppendMenuW(file, MF_STRING, Exit, L"E&xit");
    AppendMenuW(graphics, MF_STRING, SelectDx11, L"DirectX 11");
    AppendMenuW(graphics, MF_STRING, SelectDx12, L"DirectX 12");
    AppendMenuW(settings, MF_POPUP, reinterpret_cast<UINT_PTR>(graphics), L"Graphics API");
    AppendMenuW(edit, MF_POPUP, reinterpret_cast<UINT_PTR>(settings), L"Engine Settings");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(file), L"&File");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(edit), L"&Edit");
    if (!SetMenu(m_window, menu))
    {
        const DWORD error = GetLastError();
        DestroyMenu(menu);
        LogWin32Error("SetMenu (editor)", error);
        return false;
    }
    m_graphicsMenu = graphics;

    constexpr int buttonWidth = 76;
    constexpr int buttonSpacing = 6;
    const int left = (ViewportWidth - (3 * buttonWidth + 2 * buttonSpacing)) / 2;
    const auto createButton = [&](const wchar_t* text, Command command, int index)
    {
        return CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            left + index * (buttonWidth + buttonSpacing), 7, buttonWidth, 28, m_window,
            reinterpret_cast<HMENU>(static_cast<UINT_PTR>(command)), instance, nullptr);
    };
    m_play = createButton(L"Play", Play, 0);
    m_pause = createButton(L"Pause", Pause, 1);
    m_stop = createButton(L"Stop", Stop, 2);
    const HWND logo = CreateWindowExW(0, L"STATIC", L"HE", WS_CHILD | WS_VISIBLE | SS_CENTER,
        8, 12, 32, 22, m_window, nullptr, instance, nullptr);
    if (!m_play || !m_pause || !m_stop || !logo)
    {
        LogError("Could not create the editor toolbar.");
        return false;
    }

    UpdateTransport();
    return SelectGraphicsApi(api);
}

bool Application::SelectGraphicsApi(GraphicsApi api)
{
    if (m_renderer && m_api == api)
        return true;

    // A separate child window lets a new swap chain initialize before the old one is released.
    const HWND viewport = CreateWindowExW(0, L"STATIC", nullptr, WS_CHILD,
        0, ToolbarHeight, ViewportWidth, ViewportHeight, m_window, nullptr, m_instance, nullptr);
    if (!viewport)
    {
        LogWin32Error("CreateWindowExW (viewport)", GetLastError());
        return false;
    }

    auto renderer = CreateRenderer(api, viewport);
    if (!renderer)
    {
        DestroyWindow(viewport);
        return false;
    }

    m_renderer = std::move(renderer);
    if (m_viewport)
        DestroyWindow(m_viewport);
    m_viewport = viewport;
    m_api = api;
    ShowWindow(m_viewport, SW_SHOW);
    CheckMenuRadioItem(m_graphicsMenu, SelectDx11, SelectDx12,
        api == GraphicsApi::Direct3D11 ? SelectDx11 : SelectDx12, MF_BYCOMMAND);
    LogInfo(api == GraphicsApi::Direct3D11 ? "Editor viewport uses DirectX 11." : "Editor viewport uses DirectX 12.");
    return true;
}

void Application::Show(int showCommand) const
{
    ShowWindow(m_window, showCommand);
}

bool Application::IsMinimized() const
{
    return IsIconic(m_window) != FALSE;
}

float Application::ElapsedSeconds() const
{
    const auto elapsed = m_playedTime +
        (m_playback == Playback::Playing ? Clock::now() - m_playStarted : Clock::duration::zero());
    return std::chrono::duration<float>(elapsed).count();
}

bool Application::Render(const ClearColor& color) const
{
    return m_renderer->Render(color);
}

bool Application::TestPreviewControls()
{
    const auto send = [&](Command command) { SendMessageW(m_window, WM_COMMAND, command, 0); };
    send(Play);
    if (m_playback != Playback::Playing || IsWindowEnabled(m_play))
        return false;
    send(Pause);
    const auto pausedAt = ElapsedSeconds();
    if (m_playback != Playback::Paused || IsWindowEnabled(m_pause) || ElapsedSeconds() != pausedAt)
        return false;
    send(Play);
    if (m_playback != Playback::Playing || ElapsedSeconds() < pausedAt)
        return false;
    send(Stop);
    if (m_playback != Playback::Stopped || ElapsedSeconds() != 0.0f || IsWindowEnabled(m_stop))
        return false;

    // Drive the same menu command used by the editor and render after switching.
    const auto otherApi = m_api == GraphicsApi::Direct3D11 ? GraphicsApi::Direct3D12 : GraphicsApi::Direct3D11;
    send(otherApi == GraphicsApi::Direct3D11 ? SelectDx11 : SelectDx12);
    return m_api == otherApi && Render({0.08f, 0.12f, 0.20f, 1.0f});
}

void Application::HandleCommand(UINT command)
{
    switch (command)
    {
    case Play:
        if (m_playback != Playback::Playing)
        {
            m_playStarted = Clock::now();
            m_playback = Playback::Playing;
        }
        break;
    case Pause:
        if (m_playback == Playback::Playing)
        {
            m_playedTime += Clock::now() - m_playStarted;
            m_playback = Playback::Paused;
        }
        break;
    case Stop:
        m_playedTime = Clock::duration::zero();
        m_playback = Playback::Stopped;
        break;
    case SelectDx11:
    case SelectDx12:
        if (!SelectGraphicsApi(command == SelectDx11 ? GraphicsApi::Direct3D11 : GraphicsApi::Direct3D12))
            LogError("Could not change the editor graphics API.");
        return;
    case Exit:
        PostQuitMessage(0);
        return;
    default:
        return;
    }
    UpdateTransport();
}

void Application::UpdateTransport() const
{
    EnableWindow(m_play, m_playback != Playback::Playing);
    EnableWindow(m_pause, m_playback == Playback::Playing);
    EnableWindow(m_stop, m_playback != Playback::Stopped);
}

LRESULT CALLBACK Application::WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_NCCREATE)
    {
        const auto creation = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(creation->lpCreateParams));
    }
    if (message == WM_COMMAND)
    {
        const auto app = reinterpret_cast<Application*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        if (app)
            app->HandleCommand(LOWORD(wParam));
        return 0;
    }
    if (message == WM_CLOSE)
    {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}
}
