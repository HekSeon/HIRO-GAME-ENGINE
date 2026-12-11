#include "Application.h"
#include "Core/Log.h"
#include "SceneCollision.h"
#include "ProjectExport.h"
#include "Core/Windows/KeyboardInput.h"
#include "Renderer/BasicShaders.h"
#include "Scripting/NativePlayerModule.h"
#ifdef HIRO_ENABLE_CSHARP
#include "Scripting/ManagedGame.h"
#endif

#include <commctrl.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <windowsx.h>
#include <cmath>
#include <cwctype>
#include <numbers>
#include <algorithm>
#include <string>
#include <vector>
#include <fstream>

#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace Hiro
{
namespace
{
constexpr wchar_t EditorClass[] = L"HiroEditorWindow";
constexpr wchar_t OpenGLViewportClass[] = L"HiroOpenGLViewport";
constexpr int ViewportWidth = 896;
constexpr int ViewportHeight = 504;
constexpr int SceneWidth = 222;
constexpr int InspectorWidth = 300;
constexpr int EditorWidth = SceneWidth + ViewportWidth + InspectorWidth;
constexpr int ToolbarHeight = 42;
constexpr int ViewportToolbarHeight = 54;
constexpr ClearColor EditorViewportColor{0.085f, 0.093f, 0.112f, 1.0f};
constexpr int TransportButtonWidth = 76;
constexpr int TransportButtonSpacing = 6;
constexpr int TransportWidth = 3 * TransportButtonWidth + 2 * TransportButtonSpacing;
constexpr int ConsoleHeight = 196;
constexpr int MinBottomPanelHeight = 84;
constexpr int MinContentHeight = 394;
constexpr int EditorHeight = ToolbarHeight + ViewportHeight + ConsoleHeight;
constexpr int MinEditorWidth = 800;
constexpr int MinEditorHeight = 560;
constexpr int AssetsWidth = 560;
constexpr int DefaultAssetFoldersDivider = 113;
constexpr int MinAssetFoldersDivider = 82;
constexpr int MaxAssetFoldersDivider = 350;
constexpr int AssetFoldersTop = 27;
constexpr int MinSceneWidth = 120;
constexpr int MaxSceneWidth = 320;
constexpr int MinInspectorWidth = 180;
constexpr int MaxInspectorWidth = 380;
constexpr int MinAssetsWidth = 330;
constexpr int MaxAssetsWidth = 700;
constexpr int DividerWidth = 10;
constexpr float MoveHandleLength = 54.0f;
constexpr float MoveHandleHitWidth = 8.0f;
constexpr int ViewportGridStep = 25;
constexpr int MinViewportWidth = 300;
constexpr UINT ConsoleId = 200;
constexpr int ConsoleRowHeight = 17;
constexpr COLORREF ConsoleBackground = RGB(23, 25, 29);
constexpr COLORREF EditorBackground = RGB(33, 32, 34);
constexpr COLORREF EditorText = RGB(239, 233, 225);
constexpr COLORREF EditorAccent = RGB(248, 179, 73);
constexpr UINT LogoId = 201;
constexpr UINT BuildStatusId = 202;
constexpr COLORREF PanelHeader = RGB(40, 41, 45);
constexpr UINT SceneHeadingId = 203;
constexpr UINT InspectorHeadingId = 204;
constexpr UINT ViewportHeadingId = 205;
constexpr UINT AssetsHeadingId = 206;
constexpr UINT ConsoleHeadingId = 207;
constexpr UINT TransformHeadingId = 208;
constexpr std::array<const wchar_t*, 4> MenuLabels{L"File", L"Edit", L"Scene", L"Window"};
constexpr UINT FirstToolbarMenuId = 220;
constexpr UINT InspectorNumberHeight = 224;
constexpr UINT OpenViewportZoom = 225;
constexpr LRESULT PlatformsGroup = -2;
constexpr LRESULT CameraRow = -3;

std::filesystem::path EditorLayoutPath()
{
    const DWORD size = GetEnvironmentVariableW(L"LOCALAPPDATA", nullptr, 0);
    if (size == 0)
        return {};
    std::wstring directory(size, L'\0');
    const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", directory.data(), size);
    if (length == 0 || length >= size)
        return {};
    directory.resize(length);
    return std::filesystem::path(directory) / L"Hiro" / L"EditorLayout.ini";
}
constexpr std::array<const wchar_t*, 3> ColorChannels{L"Red", L"Green", L"Blue"};
constexpr std::array TransformLabels{L"Position X", L"Position Y", L"Scale", L"Rotation Z", L"Height"};
constexpr size_t RotationField = 3;
constexpr size_t HeightField = 4;
enum Command : UINT
{
    Play = 100, Pause, Stop, SelectDx11, SelectDx12, Exit, ResetInspector, Save,
    RefreshAssetList, NewScriptMenu, NewCSharpScript, NewCppScript, AssetList, AssetUp, Open, SceneList, NewProject,
    UndoScene, RedoScene, SaveProjectAs, ImportAssetFile, AddTriangle, RemoveTriangle, AddQuad,
    OpenTintMenu, TintOriginal, TintAmber, TintMint, TintViolet, SetPlayerMesh, ToggleObstacle, ToggleGoal,
    RunProject, SelectOpenGL, SelectVulkan, DuplicateMesh, TintCustom, RenameMesh,
    SpeedHalf, SpeedNormal, SpeedFast, ExportProject, ClearConsole, ToggleConsoleErrors, CopyConsoleText,
    Zoom50, Zoom100, Zoom150, Zoom200, FocusScene, FocusAssets, FocusConsole, PlayerScript,
    AssetFolders, AssetSearch, NewAssetFolder, PlayerSpeedField, PlayerJumpField, PlayerLeftField,
    PlayerRightField, PlayerJumpKeyField, RemoveScript, CaptureLeftKey, CaptureRightKey, CaptureJumpKey,
    ToggleViewportGrid, ToggleViewportSnap, ResetViewportCamera, FrameSelected, ToggleAssetsList,
    InspectorNumberX, InspectorNumberY, InspectorNumberScale, InspectorNumberRotation, SceneSearch,
    ToggleConsoleWarnings, RenameAssetFolderCommand, ToggleGameBackground, OpenSceneAddMenu, OpenAssetScript,
    AssignSelectedAssetScript, ResetEditorLayout, OpenComponentMenu, ComponentChoice, ComponentValue, ApplyComponent
};

struct TintPreset { const wchar_t* name; COLORREF color; };
constexpr TintPreset TintPresets[]{
    {L"Original", RGB(255, 255, 255)}, {L"Amber", RGB(255, 190, 76)},
    {L"Mint", RGB(104, 255, 194)}, {L"Violet", RGB(193, 121, 255)}
};

bool HighContrastEnabled()
{
    HIGHCONTRASTW settings{sizeof(settings)};
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(settings), &settings, 0) &&
        (settings.dwFlags & HCF_HIGHCONTRASTON);
}

bool AddAssetTypeIcon(HIMAGELIST icons, int size, const wchar_t* label, COLORREF color)
{
    const HDC screen = GetDC(nullptr);
    if (!screen)
        return false;
    const HDC canvas = CreateCompatibleDC(screen);
    const HBITMAP bitmap = CreateCompatibleBitmap(screen, size, size);
    ReleaseDC(nullptr, screen);
    bool added = false;
    if (canvas && bitmap)
    {
        constexpr COLORREF mask = RGB(255, 0, 255);
        auto previous = SelectObject(canvas, bitmap);
        RECT bounds{0, 0, size, size};
        const auto brush = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
        SetDCBrushColor(canvas, mask);
        FillRect(canvas, &bounds, brush);
        // Folded page silhouette with a language mark that stays legible in list view.
        const LONG inset = size / 7;
        const LONG fold = size / 5;
        const POINT page[]{
            {inset, 1}, {size - inset - fold, 1}, {size - inset, 1 + fold},
            {size - inset, size - 2}, {inset, size - 2}
        };
        const auto previousPen = SelectObject(canvas, GetStockObject(DC_PEN));
        const auto previousBrush = SelectObject(canvas, brush);
        SetDCPenColor(canvas, color);
        SetDCBrushColor(canvas, RGB(42, 42, 47));
        Polygon(canvas, page, static_cast<int>(std::size(page)));
        const POINT corner[]{{page[1].x, page[1].y}, {page[1].x, page[2].y}, page[2]};
        Polyline(canvas, corner, static_cast<int>(std::size(corner)));
        SelectObject(canvas, previousBrush);
        SelectObject(canvas, previousPen);
        bounds = {inset, fold, size - inset + 1, size - 2};
        SetBkMode(canvas, TRANSPARENT);
        SetTextColor(canvas, color);
        const HFONT font = CreateFontW(size * 3 / 8, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, FF_SWISS, L"Segoe UI");
        if (font)
        {
            const auto previousFont = SelectObject(canvas, font);
            DrawTextW(canvas, label, -1, &bounds, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(canvas, previousFont);
            DeleteObject(font);
        }
        SelectObject(canvas, previous);
        added = ImageList_AddMasked(icons, bitmap, mask) >= 0;
    }
    if (bitmap)
        DeleteObject(bitmap);
    if (canvas)
        DeleteDC(canvas);
    return added;
}

int AssetFileIcon(const std::filesystem::path& path)
{
    auto extension = path.extension().wstring();
    std::ranges::transform(extension, extension.begin(), [](wchar_t c) { return std::towlower(c); });
    if (extension == L".cs")
        return 3;
    if (extension == L".bmp")
        return 4;
    if (extension == L".cpp" || extension == L".cc" || extension == L".cxx" ||
        extension == L".h" || extension == L".hh" || extension == L".hpp" || extension == L".hxx" || extension == L".inl")
        return 2;
    return 1;
}

void DrawEditorButton(const DRAWITEMSTRUCT& item, bool active)
{
    const bool disabled = (item.itemState & ODS_DISABLED) != 0;
    const bool pressed = active || (item.itemState & ODS_SELECTED) != 0;
    const bool focused = (item.itemState & ODS_FOCUS) != 0;
    const bool highContrast = HighContrastEnabled();
    const bool toolbarMenu = item.CtlID >= FirstToolbarMenuId && item.CtlID < FirstToolbarMenuId + MenuLabels.size();
    const bool componentButton = item.CtlID == OpenComponentMenu;
    const COLORREF fill = highContrast ? GetSysColor(active ? COLOR_HIGHLIGHT : COLOR_BTNFACE) :
        toolbarMenu ? (pressed || focused ? PanelHeader : EditorBackground) :
        disabled ? RGB(40, 39, 41) : pressed ? RGB(95, 65, 27) :
        componentButton ? EditorBackground : RGB(54, 45, 34);
    const COLORREF text = highContrast ? GetSysColor(active ? COLOR_HIGHLIGHTTEXT : disabled ? COLOR_GRAYTEXT : COLOR_BTNTEXT) :
        (toolbarMenu && !focused && !pressed) || componentButton ? EditorText :
        disabled ? RGB(151, 143, 133) : EditorAccent;
    SetDCBrushColor(item.hDC, fill);
    FillRect(item.hDC, &item.rcItem, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    SetDCBrushColor(item.hDC, highContrast ? GetSysColor(COLOR_WINDOWFRAME) :
        disabled ? RGB(72, 69, 70) : RGB(178, 121, 50));
    if (!toolbarMenu || highContrast)
        FrameRect(item.hDC, &item.rcItem, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));

    RECT bounds = item.rcItem;
    if (item.CtlID == Play || item.CtlID == Pause || item.CtlID == Stop)
    {
        // Keep the window text for assistive technology while painting the transport glyph.
        const LONG x = (bounds.left + bounds.right) / 2;
        const LONG y = (bounds.top + bounds.bottom) / 2;
        const auto brush = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
        SetDCBrushColor(item.hDC, text);
        if (item.CtlID == Play)
        {
            const POINT triangle[]{{x - 5, y - 7}, {x + 7, y}, {x - 5, y + 7}};
            const auto previousBrush = SelectObject(item.hDC, brush);
            const auto previousPen = SelectObject(item.hDC, GetStockObject(NULL_PEN));
            Polygon(item.hDC, triangle, static_cast<int>(std::size(triangle)));
            SelectObject(item.hDC, previousPen);
            SelectObject(item.hDC, previousBrush);
        }
        else if (item.CtlID == Pause)
        {
            const RECT left{x - 6, y - 6, x - 2, y + 6};
            const RECT right{x + 2, y - 6, x + 6, y + 6};
            FillRect(item.hDC, &left, brush);
            FillRect(item.hDC, &right, brush);
        }
        else
        {
            const RECT square{x - 6, y - 6, x + 6, y + 6};
            FillRect(item.hDC, &square, brush);
        }
    }
    else
    {
        wchar_t label[80]{};
        GetWindowTextW(item.hwndItem, label, static_cast<int>(std::size(label)));
        SetBkMode(item.hDC, TRANSPARENT);
        SetTextColor(item.hDC, text);
        const auto controlFont = reinterpret_cast<HFONT>(SendMessageW(item.hwndItem, WM_GETFONT, 0, 0));
        const auto font = SelectObject(item.hDC, controlFont ? controlFont : GetStockObject(DEFAULT_GUI_FONT));
        DrawTextW(item.hDC, label, -1, &bounds, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(item.hDC, font);
    }
    if (focused && !(item.itemState & ODS_NOFOCUSRECT))
    {
        InflateRect(&bounds, -3, -3);
        DrawFocusRect(item.hDC, &bounds);
    }
}

void DrawConsoleLine(const DRAWITEMSTRUCT& item)
{
    SetDCBrushColor(item.hDC, ConsoleBackground);
    FillRect(item.hDC, &item.rcItem, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    if (item.itemID == static_cast<UINT>(-1))
        return;

    const auto length = SendMessageW(item.hwndItem, LB_GETTEXTLEN, item.itemID, 0);
    if (length <= 0)
        return;
    std::wstring text(static_cast<size_t>(length) + 1, L'\0');
    SendMessageW(item.hwndItem, LB_GETTEXT, item.itemID, reinterpret_cast<LPARAM>(text.data()));

    SetBkMode(item.hDC, TRANSPARENT);
    const auto level = static_cast<LogLevel>(item.itemData);
    SetTextColor(item.hDC, level == LogLevel::Error ? RGB(255, 104, 104) :
        level == LogLevel::Warning ? EditorAccent : RGB(221, 223, 226));
    const auto previousFont = SelectObject(item.hDC, GetStockObject(ANSI_FIXED_FONT));
    RECT bounds = item.rcItem;
    bounds.left += 8;
    DrawTextW(item.hDC, text.data(), static_cast<int>(length), &bounds,
        DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(item.hDC, previousFont);
}

void DrawEditorListRow(const DRAWITEMSTRUCT& item)
{
    const bool selected = (item.itemState & ODS_SELECTED) != 0;
    const bool highContrast = HighContrastEnabled();
    const bool sceneRow = item.CtlID == SceneList;
    const auto background = highContrast ? GetSysColor(selected ? COLOR_HIGHLIGHT : COLOR_WINDOW) :
        selected && !sceneRow ? RGB(91, 67, 37) : ConsoleBackground;
    SetDCBrushColor(item.hDC, background);
    FillRect(item.hDC, &item.rcItem, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    if (item.itemID == static_cast<UINT>(-1))
        return;
    if (sceneRow && selected && !highContrast)
    {
        const auto previousPen = SelectObject(item.hDC, GetStockObject(DC_PEN));
        const auto previousBrush = SelectObject(item.hDC, GetStockObject(DC_BRUSH));
        SetDCPenColor(item.hDC, RGB(145, 101, 47));
        SetDCBrushColor(item.hDC, RGB(91, 67, 37));
        const auto& row = item.rcItem;
        RoundRect(item.hDC, row.left + 2, row.top + 1, row.right - 2, row.bottom - 1, 6, 6);
        SelectObject(item.hDC, previousPen);
        SelectObject(item.hDC, previousBrush);
    }
    const auto length = SendMessageW(item.hwndItem, LB_GETTEXTLEN, item.itemID, 0);
    if (length > 0)
    {
        std::wstring text(static_cast<size_t>(length) + 1, L'\0');
        SendMessageW(item.hwndItem, LB_GETTEXT, item.itemID, reinterpret_cast<LPARAM>(text.data()));
        SetBkMode(item.hDC, TRANSPARENT);
        SetTextColor(item.hDC, highContrast ? GetSysColor(selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT) :
            selected ? EditorAccent : EditorText);
        const auto font = reinterpret_cast<HFONT>(SendMessageW(item.hwndItem, WM_GETFONT, 0, 0));
        const auto previousFont = SelectObject(item.hDC, font ? font : GetStockObject(DEFAULT_GUI_FONT));
        RECT bounds = item.rcItem;
        bounds.left += 5;
        bounds.right -= 4;
        DrawTextW(item.hDC, text.data(), static_cast<int>(length), &bounds,
            DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
        SelectObject(item.hDC, previousFont);
    }
    if ((item.itemState & ODS_FOCUS) && !(item.itemState & ODS_NOFOCUSRECT))
        DrawFocusRect(item.hDC, &item.rcItem);
}
}

Application::~Application()
{
    if (m_previewBuild)
        CloseHandle(m_previewBuild->process);
    if (m_shortcuts)
        DestroyAcceleratorTable(m_shortcuts);
    m_renderer.reset();
    if (m_window)
        DestroyWindow(m_window);
    if (m_editorFont)
        DeleteObject(m_editorFont);
    if (m_menuRoot)
        DestroyMenu(m_menuRoot);
    for (const HANDLE icons : m_assetIcons)
        if (icons)
            ImageList_Destroy(static_cast<HIMAGELIST>(icons));
}

bool Application::Initialize(HINSTANCE instance, const std::filesystem::path& projectPath,
    const ProjectSettings& settings, NativePlayerModule& nativePlayer, ManagedGame* managedGame)
{
    m_nativePlayer = &nativePlayer;
    m_managedGame = managedGame;
    m_instance = instance;
    ResetPanelLayout();
    LoadPanelLayout();
    m_projectPath = projectPath;
    m_customColors.fill(RGB(255, 255, 255));
    m_savedSettings = settings;
    m_managedPlayer = settings.managedPlayer;
    m_playerScriptRemoved = settings.playerScriptRemoved;
    m_goalScript = settings.goalScript;
    m_playerControls = settings.playerControls;
    m_camera = settings.camera;
    m_playerSpeedPercent = settings.playerSpeedPercent;
    m_backgroundTint = settings.backgroundTint;
    m_primaryMesh = {settings.meshPosition, settings.meshScale, settings.meshRotation, MeshShape::Triangle,
        settings.meshTint, settings.meshName};
    m_extraMeshes = settings.extraMeshes;
    m_playerMesh = settings.playerMesh;
    m_obstacles = settings.obstacleMask;
    m_goalMesh = settings.goalMesh;
    m_checkpointMesh = settings.checkpointMesh;
    m_componentScripts = settings.componentScripts;
    m_sceneSelection = settings.amberGrove ? m_playerMesh + 1 : 0;
    WNDCLASSW windowClass{};
    windowClass.hInstance = instance;
    windowClass.lpfnWndProc = WindowProc;
    windowClass.lpszClassName = EditorClass;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground = nullptr;
    if (!RegisterClassW(&windowClass))
    {
        LogWin32Error("RegisterClassW (editor)", GetLastError());
        return false;
    }

    constexpr DWORD style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
    RECT bounds{0, 0, EditorWidth, EditorHeight};
    AdjustWindowRect(&bounds, style, FALSE);
    const std::wstring title = std::wstring(L"Hiro | ") +
        (projectPath.empty() ? L"Untitled" : projectPath.filename().wstring());
    m_window = CreateWindowExW(0, EditorClass, title.c_str(), style, CW_USEDEFAULT, CW_USEDEFAULT,
        bounds.right - bounds.left, bounds.bottom - bounds.top, nullptr, nullptr, instance, this);
    if (!m_window)
    {
        LogWin32Error("CreateWindowExW (editor)", GetLastError());
        return false;
    }
    const BOOL darkCaption = !HighContrastEnabled();
    DwmSetWindowAttribute(m_window, DWMWA_USE_IMMERSIVE_DARK_MODE, &darkCaption, sizeof(darkCaption));

    const HMENU menu = CreateMenu();
    const HMENU file = CreatePopupMenu();
    const HMENU edit = CreatePopupMenu();
    const HMENU scene = CreatePopupMenu();
    const HMENU window = CreatePopupMenu();
    const HMENU settingsMenu = CreatePopupMenu();
    const HMENU graphics = CreatePopupMenu();
    const HMENU speed = CreatePopupMenu();
    const HMENU zoom = CreatePopupMenu();
    if (!menu || !file || !edit || !scene || !window || !settingsMenu || !graphics || !speed || !zoom)
    {
        for (const HMENU handle : {menu, file, edit, scene, window, settingsMenu, graphics, speed, zoom})
            if (handle)
                DestroyMenu(handle);
        LogError("Could not create the editor menus.");
        return false;
    }

    AppendMenuW(file, MF_STRING, Open, L"&Open Project...\tCtrl+O");
    AppendMenuW(file, MF_STRING, Save, L"&Save Project\tCtrl+S");
    AppendMenuW(file, MF_STRING, NewProject, L"&New Project...\tCtrl+N");
    AppendMenuW(file, MF_STRING, SaveProjectAs, L"Save Project &As...\tCtrl+Shift+S");
    AppendMenuW(file, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(file, MF_STRING, RunProject, L"&Run Project\tF6");
    AppendMenuW(file, MF_STRING, ExportProject, L"E&xport Game");
    AppendMenuW(file, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(file, MF_STRING, Exit, L"E&xit");
    AppendMenuW(graphics, MF_STRING, SelectDx11, L"DirectX 11");
    AppendMenuW(graphics, MF_STRING, SelectDx12, L"DirectX 12");
    AppendMenuW(graphics, MF_STRING, SelectOpenGL, L"OpenGL");
#ifdef HIRO_ENABLE_VULKAN
    AppendMenuW(graphics, MF_STRING, SelectVulkan, L"Vulkan");
#endif
    AppendMenuW(settingsMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(graphics), L"Graphics API");
    AppendMenuW(speed, MF_STRING, SpeedHalf, L"50%");
    AppendMenuW(speed, MF_STRING, SpeedNormal, L"100%");
    AppendMenuW(speed, MF_STRING, SpeedFast, L"150%");
    AppendMenuW(settingsMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(speed), L"Player Speed");
    AppendMenuW(zoom, MF_STRING, Zoom50, L"50%");
    AppendMenuW(zoom, MF_STRING, Zoom100, L"100%");
    AppendMenuW(zoom, MF_STRING, Zoom150, L"150%");
    AppendMenuW(zoom, MF_STRING, Zoom200, L"200%");
    AppendMenuW(settingsMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(zoom), L"Camera Zoom");
    AppendMenuW(edit, MF_STRING | MF_GRAYED, UndoScene, L"&Undo\tCtrl+Z");
    AppendMenuW(edit, MF_STRING | MF_GRAYED, RedoScene, L"&Redo\tCtrl+Y");
    AppendMenuW(edit, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(edit, MF_STRING, AddTriangle, L"Add &Triangle");
    AppendMenuW(edit, MF_STRING | MF_GRAYED, RemoveTriangle, L"Remove Selected Mesh");
    AppendMenuW(edit, MF_STRING, AddQuad, L"Add &Quad");
    AppendMenuW(edit, MF_STRING | MF_GRAYED, DuplicateMesh, L"&Duplicate Mesh\tCtrl+D");
    AppendMenuW(edit, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(edit, MF_POPUP, reinterpret_cast<UINT_PTR>(settingsMenu), L"Engine Settings");
    AppendMenuW(scene, MF_STRING, AddTriangle, L"Add &Triangle");
    AppendMenuW(scene, MF_STRING, AddQuad, L"Add &Plane");
    AppendMenuW(scene, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(scene, MF_STRING, DuplicateMesh, L"&Duplicate Selection\tCtrl+D");
    AppendMenuW(scene, MF_STRING, RemoveTriangle, L"&Remove Selected Mesh");
    AppendMenuW(scene, MF_STRING, FrameSelected, L"&Frame Selected\tCtrl+F");
    AppendMenuW(window, MF_STRING, FocusScene, L"&Scene");
    AppendMenuW(window, MF_STRING, FocusAssets, L"&Assets");
    AppendMenuW(window, MF_STRING, FocusConsole, L"&Console");
    AppendMenuW(window, MF_STRING | MF_CHECKED, ToggleViewportGrid, L"Viewport &Grid");
    AppendMenuW(window, MF_STRING, ToggleViewportSnap, L"&Snap to Grid");
    AppendMenuW(window, MF_STRING, ResetViewportCamera, L"Reset Camera View");
    AppendMenuW(window, MF_STRING, ToggleGameBackground, L"Show Game Background");
    AppendMenuW(window, MF_STRING, ResetEditorLayout, L"Reset Panel Layout");
    AppendMenuW(window, MF_STRING, FrameSelected, L"&Frame Selected\tCtrl+F");
    AppendMenuW(window, MF_STRING, ToggleAssetsList, L"Assets &List View");
    const HMENU sections[]{file, edit, scene, window};
    for (UINT index = 0; index < MenuLabels.size(); ++index)
        AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(sections[index]), MenuLabels[index]);
    // The detached root owns the popup menus. Toolbar buttons are their visible anchors.
    m_menuRoot = menu;
    m_windowMenu = window;
    m_graphicsMenu = graphics;
    m_speedMenu = speed;
    m_zoomMenu = zoom;
    m_fileMenu = file;
    m_editMenu = edit;
    m_sceneMenu = scene;
    ACCEL shortcuts[]{
        {FVIRTKEY | FCONTROL, 'O', Open},
        {FVIRTKEY | FCONTROL, 'S', Save},
        {FVIRTKEY | FCONTROL, 'N', NewProject},
        {FVIRTKEY | FCONTROL | FSHIFT, 'S', SaveProjectAs},
        {FVIRTKEY | FCONTROL, 'Z', UndoScene},
        {FVIRTKEY | FCONTROL, 'Y', RedoScene},
        {FVIRTKEY | FCONTROL, 'D', DuplicateMesh},
        {FVIRTKEY | FCONTROL, 'F', FrameSelected},
        {FVIRTKEY, VK_F6, RunProject}
    };
    m_shortcuts = CreateAcceleratorTableW(shortcuts, static_cast<int>(std::size(shortcuts)));
    if (!m_shortcuts)
    {
        LogWin32Error("CreateAcceleratorTableW", GetLastError());
        return false;
    }

    const int left = (EditorWidth - TransportWidth) / 2;
    const auto createButton = [&](const wchar_t* text, Command command, int index)
    {
        return CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            left + index * (TransportButtonWidth + TransportButtonSpacing), 7, TransportButtonWidth, 28, m_window,
            reinterpret_cast<HMENU>(static_cast<UINT_PTR>(command)), instance, nullptr);
    };
    m_play = createButton(L"Play", Play, 0);
    m_pause = createButton(L"Pause", Pause, 1);
    m_stop = createButton(L"Stop", Stop, 2);
    for (UINT index = 0; index < MenuLabels.size(); ++index)
    {
        const UINT id = FirstToolbarMenuId + index;
        if (!CreateWindowExW(0, L"BUTTON", MenuLabels[index], WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
            47 + index * 55, 7, 55, 28, m_window, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id)), instance, nullptr))
            return false;
    }
    m_previewStatus = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_RIGHT | SS_ENDELLIPSIS,
        EditorWidth - 335, 12, 320, 22, m_window, nullptr, instance, nullptr);
    m_buildStatus = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_RIGHT | SS_ENDELLIPSIS,
        EditorWidth - 335, 22, 320, 17, m_window, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(BuildStatusId)), instance, nullptr);
    INITCOMMONCONTROLSEX progressControls{sizeof(progressControls), ICC_PROGRESS_CLASS};
    if (InitCommonControlsEx(&progressControls))
        m_buildProgress = CreateWindowExW(0, PROGRESS_CLASSW, nullptr, WS_CHILD | PBS_MARQUEE,
            0, 0, 0, 0, m_window, nullptr, instance, nullptr);
    const HWND logo = CreateWindowExW(0, L"STATIC", L"HE", WS_CHILD | WS_VISIBLE | SS_CENTER,
        8, 12, 32, 22, m_window, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(LogoId)), instance, nullptr);
    if (!m_play || !m_pause || !m_stop || !m_previewStatus || !m_buildStatus || !logo)
    {
        LogError("Could not create the editor toolbar.");
        return false;
    }
    m_viewportToolbar[0] = CreateWindowExW(0, L"STATIC", L"\u25C7  Scene", WS_CHILD | WS_VISIBLE,
        SceneWidth + 8, ToolbarHeight + 6, 72, 20, m_window,
        reinterpret_cast<HMENU>(static_cast<UINT_PTR>(ViewportHeadingId)), instance, nullptr);
    constexpr std::pair<UINT, const wchar_t*> viewportActions[]{
        std::pair{ToggleViewportGrid, L"Grid: On"}, std::pair{ToggleViewportSnap, L"Snap: Off"},
        std::pair{FrameSelected, L"Frame"}, std::pair{ToggleGameBackground, L"BG: Edit"},
        std::pair{OpenViewportZoom, L"100% \u25BE"}};
    for (std::size_t index = 0; index < std::size(viewportActions); ++index)
    {
        const auto& [action, label] = viewportActions[index];
        m_viewportToolbar[index + 1] = CreateWindowExW(0, L"BUTTON", label, WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            SceneWidth + 8 + static_cast<int>(index) * 56,
            ToolbarHeight + 29, 52, 22,
            m_window, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(action)), instance, nullptr);
    }
    if (std::ranges::find(m_viewportToolbar, nullptr) != m_viewportToolbar.end())
    {
        LogError("Could not create the viewport toolbar.");
        return false;
    }

    UpdateTransport();
    if (!CreateScenePanels() || !CreateAssetsPanel() || !CreateConsolePanel() ||
        !SelectGraphicsApi(settings.graphicsApi))
        return false;

    UpdateProjectControls();
    m_editorFont = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FF_SWISS, L"Segoe UI");
    if (m_editorFont)
        for (HWND child = GetWindow(m_window, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT))
            SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(m_editorFont), FALSE);
    CaptureLayout();
    MONITORINFO monitor{sizeof(monitor)};
    RECT windowBounds{};
    if (GetWindowRect(m_window, &windowBounds) &&
        GetMonitorInfoW(MonitorFromWindow(m_window, MONITOR_DEFAULTTONEAREST), &monitor))
    {
        const auto& work = monitor.rcWork;
        const int width = (std::min)(windowBounds.right - windowBounds.left, work.right - work.left);
        const int height = (std::min)(windowBounds.bottom - windowBounds.top, work.bottom - work.top);
        SetWindowPos(m_window, nullptr, std::clamp(windowBounds.left, work.left, work.right - width),
            std::clamp(windowBounds.top, work.top, work.bottom - height), width, height,
            SWP_NOZORDER | SWP_NOACTIVATE);
    }
    LayoutEditor();
    if (!m_projectPath.empty())
        LogInfo("Project loaded.");
    RefreshConsole();
    return true;
}

void Application::CaptureLayout()
{
    // Record child rectangles once, so repeated resizes never accumulate rounding errors.
    for (HWND child = GetWindow(m_window, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT))
    {
        if (child == m_viewport || child == m_play || child == m_pause || child == m_stop ||
            child == m_previewStatus || child == m_buildStatus || child == m_buildProgress ||
            std::ranges::find(m_viewportToolbar, child) != m_viewportToolbar.end())
            continue;
        RECT original{};
        GetWindowRect(child, &original);
        MapWindowPoints(nullptr, m_window, reinterpret_cast<POINT*>(&original), 2);
        m_layout.push_back({child, original});
    }
}

void Application::LayoutEditor()
{
    if (m_layout.empty() || IsIconic(m_window))
        return;
    RECT client{};
    GetClientRect(m_window, &client);
    if (client.right < SceneWidth + InspectorWidth || client.bottom <= ToolbarHeight + ConsoleHeight)
        return;

    if (m_dragEdit || m_cameraPanOrigin)
        ReleaseCapture();
    const int clientWidth = client.right;
    const int horizontal = clientWidth - EditorWidth;
    const int bottomHeight = BottomPanelHeight(client.bottom);
    const int bottomDelta = bottomHeight - ConsoleHeight;
    const int bottomTop = client.bottom - bottomHeight;
    const int sceneWidth = (std::min)(m_sceneWidth, clientWidth - m_inspectorWidth - MinViewportWidth);
    const int inspectorLeft = clientWidth - m_inspectorWidth;
    const int assetsDelta = AssetsPanelWidth(clientWidth) - AssetsWidth;
    const int foldersDelta = AssetFoldersDivider(clientWidth) - DefaultAssetFoldersDivider;
    const int contentHeight = bottomTop - ToolbarHeight - DividerWidth;
    for (const auto& control : m_layout)
    {
        const HWND child = control.window;
        const auto& original = control.original;
        int x = original.left;
        int y = original.top;
        int width = original.right - original.left;
        int height = original.bottom - original.top;
        if (y >= ToolbarHeight + ViewportHeight)
        {
            y += bottomTop - ToolbarHeight - ViewportHeight;
            if (child == m_assets || child == m_assetSearch)
                width += assetsDelta;
            else if (x >= AssetsWidth)
                x += assetsDelta;
            if (child == m_console)
                width += horizontal - assetsDelta;
            if (child == m_assetFolders)
                width += foldersDelta;
            else if (child == m_assets)
            {
                x += foldersDelta;
                width -= foldersDelta;
            }
            if (child == m_assets || child == m_assetFolders || child == m_console)
                height += bottomDelta;
        }
        else if (y >= ToolbarHeight)
        {
            if (x >= SceneWidth + ViewportWidth)
            {
                x += inspectorLeft - SceneWidth - ViewportWidth;
                if (child == m_removeScript || child == m_renameButton || child == m_componentValue ||
                    GetDlgCtrlID(child) == ApplyComponent ||
                    std::ranges::find(m_keyCaptureButtons, child) != m_keyCaptureButtons.end() ||
                    std::ranges::find(m_inspectorNumbers, child) != m_inspectorNumbers.end())
                    x += m_inspectorWidth - InspectorWidth;
                else if (std::ranges::find(m_playerFieldLabels, child) == m_playerFieldLabels.end() &&
                    std::ranges::find(m_inspectorLabels, child) == m_inspectorLabels.end())
                    width += m_inspectorWidth - InspectorWidth;
            }
            else if (x < SceneWidth)
            {
                if (child == m_sceneAdd)
                    x += sceneWidth - SceneWidth;
                else
                    width += sceneWidth - SceneWidth;
            }
            if (child == m_sceneList)
                height = (std::max)(1, bottomTop - DividerWidth - y - 8);
            if (child == m_componentChoice)
                height = 150;
        }
        SetWindowPos(child, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    const int transportLeft = (clientWidth - TransportWidth) / 2;
    int x = transportLeft;
    for (const HWND button : {m_play, m_pause, m_stop})
    {
        SetWindowPos(button, nullptr, x, 7, TransportButtonWidth, 28, SWP_NOZORDER | SWP_NOACTIVATE);
        x += TransportButtonWidth + TransportButtonSpacing;
    }
    // Reserve a separate area to the right so status text cannot cover the transport buttons.
    const int statusLeft = (std::max)(clientWidth - 335, x + 6);
    const int statusWidth = (std::max)(0, clientWidth - 15 - statusLeft);
    SetWindowPos(m_previewStatus, nullptr, statusLeft, 3, statusWidth, 18, SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(m_buildStatus, nullptr, statusLeft, 22, statusWidth, 17, SWP_NOZORDER | SWP_NOACTIVATE);
    if (m_buildProgress)
    {
        const int progressWidth = (std::min)(statusWidth, 160);
        SetWindowPos(m_buildProgress, nullptr, clientWidth - 15 - progressWidth, 38, progressWidth, 4,
            SWP_NOZORDER | SWP_NOACTIVATE);
    }
    SetWindowPos(m_viewportToolbar[0], nullptr, sceneWidth + 8, ToolbarHeight + 6, 72, 20,
        SWP_NOZORDER | SWP_NOACTIVATE);
    for (std::size_t index = 1; index < m_viewportToolbar.size(); ++index)
        SetWindowPos(m_viewportToolbar[index], nullptr,
            sceneWidth + 8 + static_cast<int>(index - 1) * 56,
            ToolbarHeight + 29, 52, 22, SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(m_viewport, nullptr, sceneWidth, ToolbarHeight + ViewportToolbarHeight, inspectorLeft - sceneWidth,
        (std::max)(1, contentHeight - ViewportToolbarHeight), SWP_NOZORDER | SWP_NOACTIVATE);
    if (m_assetsListView)
        ListView_SetColumnWidth(m_assets, 0, LVSCW_AUTOSIZE_USEHEADER);
    InvalidateRect(m_window, nullptr, TRUE);
}

void Application::ResetPanelLayout()
{
    m_sceneWidth = SceneWidth;
    m_inspectorWidth = InspectorWidth;
    m_assetsWidth = AssetsWidth;
    m_assetFoldersDivider = DefaultAssetFoldersDivider;
    m_bottomPanelHeight = ConsoleHeight;
}

void Application::LoadPanelLayout()
{
    const auto path = EditorLayoutPath();
    if (path.empty())
        return;
    const auto read = [&](const wchar_t* key, int fallback)
    {
        return static_cast<int>(GetPrivateProfileIntW(L"Panels", key, fallback, path.c_str()));
    };
    m_sceneWidth = std::clamp(read(L"SceneWidth", SceneWidth), MinSceneWidth, MaxSceneWidth);
    m_inspectorWidth = std::clamp(read(L"InspectorWidth", InspectorWidth), MinInspectorWidth, MaxInspectorWidth);
    m_assetsWidth = std::clamp(read(L"AssetsWidth", AssetsWidth), MinAssetsWidth, MaxAssetsWidth);
    m_assetFoldersDivider = std::clamp(read(L"AssetFoldersDivider", DefaultAssetFoldersDivider),
        MinAssetFoldersDivider, MaxAssetFoldersDivider);
    // The effective height is clamped against the current window in BottomPanelHeight.
    m_bottomPanelHeight = (std::max)(read(L"BottomHeight", ConsoleHeight), MinBottomPanelHeight);
}

void Application::SavePanelLayout() const
{
    const auto path = EditorLayoutPath();
    if (path.empty())
        return;
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    auto values = std::format(L"SceneWidth={}|InspectorWidth={}|AssetsWidth={}|AssetFoldersDivider={}|BottomHeight={}|",
        m_sceneWidth, m_inspectorWidth, m_assetsWidth, m_assetFoldersDivider, m_bottomPanelHeight);
    // Win32 writes the section in one operation. Entries and the final entry use null terminators.
    std::replace(values.begin(), values.end(), L'|', L'\0');
    if (error || !WritePrivateProfileSectionW(L"Panels", values.c_str(), path.c_str()))
        LogWarning("Could not save the editor panel layout.");
}

int Application::AssetsPanelWidth(int clientWidth) const
{
    return std::clamp(m_assetsWidth, MinAssetsWidth,
        (std::max)(MinAssetsWidth, (std::min)(MaxAssetsWidth, clientWidth - 350)));
}

int Application::BottomPanelHeight(int clientHeight) const
{
    const int maximum = (std::max)(MinBottomPanelHeight, clientHeight - ToolbarHeight - DividerWidth - MinContentHeight);
    return std::clamp(m_bottomPanelHeight, MinBottomPanelHeight, maximum);
}

int Application::AssetFoldersDivider(int clientWidth) const
{
    // Leave room for asset cards even when the main Assets panel narrows.
    return (std::min)(m_assetFoldersDivider, AssetsPanelWidth(clientWidth) - 140);
}

Application::PanelDivider Application::DividerAt(POINT point) const
{
    RECT client{};
    GetClientRect(m_window, &client);
    const int width = client.right;
    const int bottom = client.bottom - BottomPanelHeight(client.bottom);
    const int scene = (std::min)(m_sceneWidth, width - m_inspectorWidth - MinViewportWidth);
    const int inspector = width - m_inspectorWidth;
    if (point.y >= bottom - DividerWidth && point.y < bottom)
        return PanelDivider::Bottom;
    if (point.y >= bottom && std::abs(point.x - AssetsPanelWidth(width)) <= DividerWidth / 2)
        return PanelDivider::Assets;
    if (point.y >= bottom + AssetFoldersTop && std::abs(point.x - AssetFoldersDivider(width)) <= 3)
        return PanelDivider::AssetFolders;
    if (point.y >= ToolbarHeight && point.y < bottom)
    {
        if (point.x >= scene - DividerWidth && point.x < scene)
            return PanelDivider::Scene;
        if (point.x >= inspector && point.x < inspector + DividerWidth)
            return PanelDivider::Inspector;
    }
    return PanelDivider::None;
}

bool Application::HandlePanelResize(UINT message, LPARAM lParam)
{
    if (message == WM_CAPTURECHANGED)
    {
        if (m_activeDivider != PanelDivider::None)
            SavePanelLayout();
        m_activeDivider = PanelDivider::None;
        return false;
    }
    POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
    if (message == WM_SETCURSOR)
    {
        GetCursorPos(&point);
        ScreenToClient(m_window, &point);
        const auto divider = m_activeDivider == PanelDivider::None ? DividerAt(point) : m_activeDivider;
        if (divider == PanelDivider::None)
            return false;
        SetCursor(LoadCursorW(nullptr, divider == PanelDivider::Bottom ? IDC_SIZENS : IDC_SIZEWE));
        return true;
    }

    RECT client{};
    GetClientRect(m_window, &client);
    const int width = client.right;
    if (message == WM_LBUTTONDOWN)
    {
        m_activeDivider = DividerAt(point);
        if (m_activeDivider == PanelDivider::None)
            return false;
        const int scene = (std::min)(m_sceneWidth, width - m_inspectorWidth - MinViewportWidth);
        if (m_activeDivider == PanelDivider::Bottom)
            m_dividerGrabOffset = point.y - (client.bottom - BottomPanelHeight(client.bottom));
        else
        {
            const int divider = m_activeDivider == PanelDivider::Scene ? scene :
                m_activeDivider == PanelDivider::Inspector ? width - m_inspectorWidth :
                m_activeDivider == PanelDivider::AssetFolders ? AssetFoldersDivider(width) : AssetsPanelWidth(width);
            m_dividerGrabOffset = point.x - divider;
        }
        SetCapture(m_window);
        return true;
    }
    if (m_activeDivider == PanelDivider::None || GetCapture() != m_window)
        return false;

    const int divider = point.x - m_dividerGrabOffset;
    switch (m_activeDivider)
    {
    case PanelDivider::Scene:
        m_sceneWidth = std::clamp(divider, MinSceneWidth,
            (std::max)(MinSceneWidth, (std::min)(MaxSceneWidth, width - m_inspectorWidth - MinViewportWidth)));
        break;
    case PanelDivider::Inspector:
        m_inspectorWidth = std::clamp(width - divider, MinInspectorWidth,
            (std::max)(MinInspectorWidth, (std::min)(MaxInspectorWidth,
                (std::max)(m_inspectorWidth, width - m_sceneWidth - MinViewportWidth))));
        break;
    case PanelDivider::Assets:
        m_assetsWidth = divider;
        m_assetsWidth = AssetsPanelWidth(width);
        break;
    case PanelDivider::AssetFolders:
        m_assetFoldersDivider = std::clamp(divider, MinAssetFoldersDivider,
            (std::min)(MaxAssetFoldersDivider, AssetsPanelWidth(width) - 140));
        break;
    case PanelDivider::Bottom:
        m_bottomPanelHeight = client.bottom - point.y + m_dividerGrabOffset;
        m_bottomPanelHeight = BottomPanelHeight(client.bottom);
        break;
    default:
        break;
    }
    LayoutEditor();
    if (message == WM_LBUTTONUP)
        ReleaseCapture();
    return true;
}

void Application::UpdateProjectControls()
{
    SetWindowTextW(m_viewportToolbar.back(), std::format(L"{}% \u25BE", m_camera.zoomPercent).c_str());
    if (m_cameraSelected)
    {
        const std::array values{m_camera.position[0], m_camera.position[1], m_camera.zoomPercent};
        for (size_t index = 0; index < values.size(); ++index)
        {
            SendMessageW(m_inspectorSliders[index], TBM_SETPOS, TRUE, values[index]);
            SetWindowTextW(m_inspectorNumbers[index], std::to_wstring(values[index]).c_str());
        }
    }
    for (UINT item = SpeedHalf; item <= SpeedFast; ++item)
        CheckMenuItem(m_speedMenu, item, MF_BYCOMMAND |
            (m_playerSpeedPercent == 50 * static_cast<int>(item - SpeedHalf + 1) ? MF_CHECKED : MF_UNCHECKED));
    for (UINT item = Zoom50; item <= Zoom200; ++item)
        CheckMenuItem(m_zoomMenu, item, MF_BYCOMMAND |
            (m_camera.zoomPercent == 50 * static_cast<int>(item - Zoom50 + 1) ? MF_CHECKED : MF_UNCHECKED));
    const bool hasProject = !m_projectPath.empty();
    UpdateProjectTitle();
    EnableMenuItem(m_fileMenu, Save, MF_BYCOMMAND | (hasProject ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(m_fileMenu, RunProject, MF_BYCOMMAND | (hasProject ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(m_fileMenu, ExportProject, MF_BYCOMMAND | (hasProject ? MF_ENABLED : MF_GRAYED));
    EnableWindow(GetDlgItem(m_window, RefreshAssetList), hasProject);
    EnableWindow(GetDlgItem(m_window, NewScriptMenu), hasProject);
    EnableWindow(GetDlgItem(m_window, ImportAssetFile), hasProject);
}

bool Application::HasUnsavedChanges() const
{
    return m_savedSettings.graphicsApi != m_api || m_savedSettings.backgroundTint != m_backgroundTint ||
        m_savedSettings.meshPosition != m_primaryMesh.position || m_savedSettings.meshScale != m_primaryMesh.scale ||
        m_savedSettings.meshRotation != m_primaryMesh.rotation || m_savedSettings.extraMeshes != m_extraMeshes ||
        m_savedSettings.meshTint != m_primaryMesh.tint || m_savedSettings.playerMesh != m_playerMesh ||
        m_savedSettings.obstacleMask != m_obstacles || m_savedSettings.goalMesh != m_goalMesh ||
        m_savedSettings.checkpointMesh != m_checkpointMesh ||
        m_savedSettings.componentScripts != m_componentScripts ||
        m_savedSettings.meshName != m_primaryMesh.name || m_savedSettings.playerSpeedPercent != m_playerSpeedPercent ||
        m_savedSettings.camera != m_camera || m_savedSettings.managedPlayer != m_managedPlayer ||
        m_savedSettings.playerControls != m_playerControls || m_savedSettings.playerScriptRemoved != m_playerScriptRemoved ||
        m_savedSettings.goalScript != m_goalScript;
}

void Application::UpdateProjectTitle()
{
    m_titleDirty = HasUnsavedChanges();
    std::wstring title = L"Hiro | ";
    title += m_projectPath.empty() ? L"Untitled" : m_projectPath.filename().wstring();
    if (m_titleDirty)
        title += L" *";
    SetWindowTextW(m_window, title.c_str());
}

bool Application::SaveCurrentProject()
{
    ReadPlayerFields();
    const ProjectSettings settings{m_api, m_backgroundTint, m_primaryMesh.position, m_primaryMesh.scale,
        m_primaryMesh.rotation, m_extraMeshes, m_primaryMesh.tint, m_playerMesh, m_obstacles, m_goalMesh,
        m_primaryMesh.name, m_playerSpeedPercent, m_camera, IsPlatformer(), m_managedPlayer, m_playerControls,
        m_playerScriptRemoved, m_goalScript, m_savedSettings.amberGrove, m_checkpointMesh, m_componentScripts};
    if (!SaveProject(m_projectPath, settings))
    {
        MessageBoxW(m_window, L"Could not save the project. See the console for details.",
            L"Hiro", MB_OK | MB_ICONERROR);
        return false;
    }
    m_savedSettings = settings;
    UpdateProjectTitle();
    LogInfo("Project saved.");
    return true;
}

bool Application::ChooseSavedVersion(const wchar_t* title)
{
    if (m_projectPath.empty())
        return false;
    if (!HasUnsavedChanges())
        return true;
    const int answer = MessageBoxW(m_window,
        L"Save changes first? Choose No to use the last saved version.",
        title, MB_YESNOCANCEL | MB_ICONQUESTION | MB_DEFBUTTON3);
    return answer == IDNO || (answer == IDYES && SaveCurrentProject());
}

void Application::RunSavedProject()
{
    if (!ChooseSavedVersion(L"Run Project"))
        return;
    if (PrepareEditorPlay(BuildAction::Run))
        ContinueStandaloneAction(BuildAction::Run, {});
}

bool Application::LaunchSavedProject(const std::filesystem::path& executable, const std::filesystem::path& gameplayBinaries)
{
    // Pass the executable separately and quote paths so spaces survive Win32 argument parsing.
    auto commandLine = std::format(L"\"{}\" --project \"{}\"", executable.native(), m_projectPath.native());
    if (!gameplayBinaries.empty())
        commandLine += std::format(L" --gameplay-dir \"{}\"", gameplayBinaries.native());
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(executable.c_str(), commandLine.data(), nullptr, nullptr, FALSE, 0,
            nullptr, nullptr, &startup, &process))
    {
        LogWin32Error("Start game process", GetLastError());
        MessageBoxW(m_window, L"Could not start the game. See the console for details.",
            L"Hiro", MB_OK | MB_ICONERROR);
        return false;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}

namespace
{
void ReportBuildDiagnostics(const std::filesystem::path& path)
{
    std::ifstream input(path);
    std::vector<std::string> reported;
    for (std::string line; reported.size() < 24 && std::getline(input, line);)
    {
        const auto start = line.find_first_not_of(" \t\r");
        if (start == std::string::npos)
            continue;
        line.erase(0, start);
        if (!line.empty() && line.back() == '\r')
            line.pop_back();

        // MSVC and the C# compiler include a file and location before the severity.
        const bool error = line.find(": error ") != std::string::npos ||
            line.find(": fatal error ") != std::string::npos || line.starts_with("CMake Error") ||
            line.starts_with("Hiro build error:");
        const bool warning = line.find(": warning ") != std::string::npos || line.starts_with("CMake Warning");
        if ((!error && !warning) || std::ranges::find(reported, line) != reported.end())
            continue;
        reported.push_back(line);
        if (error)
            LogError(line.c_str());
        else
            LogWarning(line.c_str());
    }
}

constexpr UINT_PTR PreviewBuildTimer = 1;

}

void Application::ShowBuildState(BuildState state, std::optional<Clock::duration> elapsed)
{
    m_buildState = state;
    if (m_buildProgress)
    {
        const bool showProgress = state == BuildState::Building && m_previewBuild.has_value();
        ShowWindow(m_buildProgress, showProgress ? SW_SHOWNA : SW_HIDE);
        SendMessageW(m_buildProgress, PBM_SETMARQUEE, showProgress, 30);
    }
    std::wstring status;
    switch (state)
    {
    case BuildState::Idle: break;
    case BuildState::Building: status = L"Building gameplay..."; break;
    case BuildState::Cached: status = L"Build up to date"; break;
    case BuildState::Succeeded: status = L"Build succeeded"; break;
    case BuildState::Failed: status = L"Build failed"; break;
    }
    if (elapsed && (state == BuildState::Succeeded || state == BuildState::Failed))
        status += std::format(L" ({:.2f} s)", std::chrono::duration<double>(*elapsed).count());
    SetWindowTextW(m_buildStatus, status.c_str());
    RedrawWindow(m_buildStatus, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW);
}

bool Application::PrepareEditorPlay(BuildAction action)
{
    if (m_skipPreviewBuild || m_projectPath.empty())
        return true;
    std::filesystem::path source(HIRO_SOURCE_DIR);
    auto cacheRoot = source / L"build/editor-preview";
    bool installedSdk = false;
    if (const auto executable = CurrentExecutable())
    {
        const auto sdk = executable->parent_path() / L"GameplaySDK";
        if (GetFileAttributesW((sdk / L"cmake/BuildPreview.cmake").c_str()) != INVALID_FILE_ATTRIBUTES)
        {
            installedSdk = true;
            source = sdk;
            const auto settings = EditorLayoutPath();
            if (settings.empty())
            {
                LogError("Could not locate the user profile for the installed gameplay build cache.");
                ShowBuildState(BuildState::Failed);
                return false;
            }
            cacheRoot = settings.parent_path() / L"PreviewBuilds";
        }
    }
    const auto script = source / L"cmake/BuildPreview.cmake";
    if (GetFileAttributesW(script.c_str()) == INVALID_FILE_ATTRIBUTES)
    {
        LogWarning("Gameplay SDK unavailable. Using the packaged gameplay modules.");
        return true;
    }
#ifdef HIRO_ENABLE_CSHARP
    constexpr auto csharp = L"ON";
#else
    constexpr auto csharp = L"OFF";
#endif
#ifdef HIRO_ENABLE_VULKAN
    const auto vulkan = installedSdk ? L"OFF" : L"ON";
#else
    constexpr auto vulkan = L"OFF";
#endif
    const auto assets = std::filesystem::absolute(m_projectPath).parent_path().append(L"Assets").lexically_normal();
    auto output = cacheRoot / std::format(L"ninja-cs-{}-vk-{}", csharp, vulkan);
    // Keep each project's build and loaded gameplay fingerprint independent.
    if (installedSdk)
    {
        // Leave room for MSVC and CMake's nested object paths in a user profile.
        const auto key = std::format(L"{}|{}|{}|{}", source.native(), assets.native(), HIRO_VERSION, csharp);
        output = cacheRoot / std::format(L"{:x}", std::hash<std::wstring>{}(key));
    }
    else if (assets != (source / L"SamplePlatformer/Assets").lexically_normal())
        output /= std::filesystem::path(L"projects") / std::format(L"{:x}", std::hash<std::filesystem::path>{}(assets));
    const auto stamp = output / L"source.sha256";
    std::error_code stampError;
    const auto priorBuild = std::filesystem::last_write_time(stamp, stampError);
    std::filesystem::path cmake(HIRO_CMAKE_EXE);
    if (GetFileAttributesW(cmake.c_str()) == INVALID_FILE_ATTRIBUTES)
    {
        const DWORD size = GetEnvironmentVariableW(L"PATH", nullptr, 0);
        std::wstring searchDirectories(size, L'\0');
        std::wstring found(32768, L'\0');
        const DWORD pathLength = size == 0 ? 0 : GetEnvironmentVariableW(L"PATH", searchDirectories.data(), size);
        const DWORD length = pathLength == 0 || pathLength >= size ? 0 :
            SearchPathW(searchDirectories.c_str(), L"cmake.exe", nullptr, static_cast<DWORD>(found.size()), found.data(), nullptr);
        if (length == 0 || length >= found.size())
        {
            LogError("Install CMake and add it to PATH to build gameplay.");
            ShowBuildState(BuildState::Failed);
            return false;
        }
        found.resize(length);
        cmake = found;
    }
    auto command = std::format(L"\"{}\" \"-DSOURCE={}\" \"-DOUTPUT={}\" \"-DASSETS={}\" -DCSHARP={} -DVULKAN={} -P \"{}\"",
        cmake.native(), source.native(), output.native(), assets.native(), csharp, vulkan, script.native());
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(cmake.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
            nullptr, source.c_str(), &startup, &process))
    {
        LogWin32Error("Start preview build", GetLastError());
        ShowBuildState(BuildState::Failed);
        return false;
    }
    CloseHandle(process.hThread);
    if (!SetTimer(m_window, PreviewBuildTimer, 40, nullptr))
    {
        LogWin32Error("Start preview build timer", GetLastError());
        CloseHandle(process.hProcess);
        ShowBuildState(BuildState::Failed);
        return false;
    }
    // Resume the requested action from the window message loop after the compiler exits.
    m_previewBuild = PreviewBuild{action, process.hProcess, output,
        stampError ? std::nullopt : std::optional{priorBuild}, Clock::now()};
    UpdateTransport();
    return false;
}

void Application::PollPreviewBuild()
{
    if (!m_previewBuild)
        return;
    if (WaitForSingleObject(m_previewBuild->process, 0) == WAIT_TIMEOUT)
    {
        if (m_buildState != BuildState::Building &&
            Clock::now() - m_previewBuild->started >= std::chrono::milliseconds(180))
            ShowBuildState(BuildState::Building);
        return;
    }
    KillTimer(m_window, PreviewBuildTimer);
    auto build = std::move(*m_previewBuild);
    m_previewBuild.reset();
    const bool succeeded = FinishPreviewBuild(build);
    UpdateTransport();
    if (!succeeded)
        return;
    if (build.action == BuildAction::Play)
        StartReloadedPreview();
    else
        ContinueStandaloneAction(build.action, build.output / L"bin");
}

bool Application::FinishPreviewBuild(const PreviewBuild& build)
{
    const auto elapsed = Clock::now() - build.started;
    const auto& output = build.output;
    const auto stamp = output / L"source.sha256";
    DWORD result = STILL_ACTIVE;
    GetExitCodeProcess(build.process, &result);
    CloseHandle(build.process);
    if (result != 0)
    {
        ShowBuildState(BuildState::Failed, elapsed);
        const auto log = output / L"build.log";
        const auto path = log.u8string();
        LogError(std::format("Gameplay build failed. Build log: {}",
            reinterpret_cast<const char*>(path.c_str())).c_str());
        ReportBuildDiagnostics(log);
        m_consoleFilter.reset();
        RefreshConsole(true);
        return false;
    }
    const auto readFingerprint = [](const std::filesystem::path& path)
    {
        std::ifstream file(path);
        std::string value;
        file >> value;
        return value;
    };
    const auto fingerprint = readFingerprint(stamp);
    const auto executable = CurrentExecutable();
    std::error_code currentStampError;
    const auto currentBuild = std::filesystem::last_write_time(stamp, currentStampError);
    const auto success = !currentStampError && build.priorStamp == currentBuild ?
        BuildState::Cached : BuildState::Succeeded;
    if (success == BuildState::Succeeded)
        ReportBuildDiagnostics(output / L"build.log");
    if (fingerprint.empty() || !executable)
    {
        ShowBuildState(BuildState::Failed, elapsed);
        return false;
    }
    const auto binaries = output / L"bin";
    if (build.action != BuildAction::Play)
    {
        ShowBuildState(success, elapsed);
        return true;
    }
    if (fingerprint == m_loadedPreviewFingerprint || fingerprint == readFingerprint(executable->parent_path() / L"source.sha256"))
    {
        ShowBuildState(success, elapsed);
        return true;
    }

    if (!m_nativePlayer->Reload(binaries / L"HiroNativePlayer.dll"))
    {
        ShowBuildState(BuildState::Failed, elapsed);
        MessageBoxW(m_window, L"Could not load the rebuilt player module. See the console for details.",
            L"Hiro", MB_OK | MB_ICONERROR);
        return false;
    }
#ifdef HIRO_ENABLE_CSHARP
    const auto managedStamp = L"Managed/source.sha256";
    if (m_loadedManagedFingerprint.empty())
        m_loadedManagedFingerprint = readFingerprint(executable->parent_path() / managedStamp);
    const auto nextManaged = readFingerprint(binaries / managedStamp);
    if (nextManaged.empty() || (nextManaged != m_loadedManagedFingerprint &&
        !m_managedGame->Reload(binaries / L"Managed/Hiro.Game.dll")))
    {
        ShowBuildState(BuildState::Failed, elapsed);
        LogError("Could not load the rebuilt C# gameplay. Preview was not started.");
        MessageBoxW(m_window, L"Could not load C# gameplay. See the console for details.",
            L"Hiro", MB_OK | MB_ICONERROR);
        return false;
    }
    if (nextManaged != m_loadedManagedFingerprint)
        LogInfo("C# gameplay reloaded in the editor.");
    m_loadedManagedFingerprint = nextManaged;
#endif
    m_loadedPreviewFingerprint = fingerprint;
    ShowBuildState(success, elapsed);
    LogInfo("C++ player and goal code reloaded in the editor.");
    return true;
}

void Application::ExportSavedProject()
{
    if (!ChooseSavedVersion(L"Export Game"))
        return;
    if (PrepareEditorPlay(BuildAction::Export))
        ContinueStandaloneAction(BuildAction::Export, {});
}

void Application::ContinueStandaloneAction(BuildAction action, const std::filesystem::path& gameplayBinaries)
{
    if (action == BuildAction::Run)
    {
        const auto executable = CurrentExecutable();
        if (executable && LaunchSavedProject(*executable, gameplayBinaries))
            LogInfo("Game launched in a separate window.");
        return;
    }
    const auto destination = ExportGame(m_projectPath, gameplayBinaries);
    if (!destination)
    {
        MessageBoxW(m_window, L"Could not export the game. See the console for details.", L"Hiro", MB_OK | MB_ICONERROR);
        return;
    }
    const auto path = destination->u8string();
    LogInfo(std::format("Game exported to {}.", reinterpret_cast<const char*>(path.c_str())).c_str());
}

bool Application::ConfirmProjectChange()
{
    if (!HasUnsavedChanges())
        return true;
    if (m_projectPath.empty())
        return MessageBoxW(m_window, L"Discard the unsaved settings?", L"Hiro",
            MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;

    const int answer = MessageBoxW(m_window, L"Save changes to the current project?", L"Hiro",
        MB_YESNOCANCEL | MB_ICONQUESTION | MB_DEFBUTTON3);
    return answer == IDNO || (answer == IDYES && SaveCurrentProject());
}

void Application::ChooseProject(ProjectDialog action)
{
    const bool open = action == ProjectDialog::Open;
    const bool saveAs = action == ProjectDialog::SaveAs;
    std::wstring filename(32768, L'\0');
    const auto initialDirectory = m_projectPath.parent_path();
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = m_window;
    dialog.lpstrFilter = L"Hiro Projects (*.hiro; *.hero)\0*.hiro;*.hero\0";
    dialog.lpstrTitle = open ? L"Open Hiro Project" : saveAs ? L"Save Hiro Project As" : L"New Hiro Project";
    dialog.lpstrDefExt = L"hiro";
    dialog.lpstrFile = filename.data();
    dialog.lpstrInitialDir = initialDirectory.empty() ? nullptr : initialDirectory.c_str();
    dialog.nMaxFile = static_cast<DWORD>(filename.size());
    dialog.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (open)
        dialog.Flags |= OFN_FILEMUSTEXIST;
    if (!(open ? GetOpenFileNameW(&dialog) : GetSaveFileNameW(&dialog)))
    {
        if (const auto error = CommDlgExtendedError(); error != 0)
            LogError(std::format("Could not open the project picker (0x{:08X}).", error).c_str());
        return;
    }

    const std::filesystem::path path(filename.c_str());
    ProjectSettings settings;
    const auto extension = path.extension().native();
    if ((_wcsicmp(extension.c_str(), L".hiro") != 0 && _wcsicmp(extension.c_str(), L".hero") != 0) ||
        (open && !LoadProject(path, settings)))
    {
        LogError("Expected a valid .hiro or .hero project path.");
        MessageBoxW(m_window, L"Choose a valid .hiro or .hero project path.", L"Hiro", MB_OK | MB_ICONERROR);
        return;
    }
    if ((open && path == m_projectPath) || (!saveAs && !ConfirmProjectChange()))
        return;

    if (!open)
    {
        settings.graphicsApi = m_api;
        if (saveAs)
        {
            settings.backgroundTint = m_backgroundTint;
            settings.meshPosition = m_primaryMesh.position;
            settings.meshScale = m_primaryMesh.scale;
            settings.meshRotation = m_primaryMesh.rotation;
            settings.extraMeshes = m_extraMeshes;
            settings.meshTint = m_primaryMesh.tint;
            settings.meshName = m_primaryMesh.name;
            settings.playerSpeedPercent = m_playerSpeedPercent;
            settings.playerMesh = m_playerMesh;
            settings.obstacleMask = m_obstacles;
            settings.goalMesh = m_goalMesh;
            settings.checkpointMesh = m_checkpointMesh;
            settings.componentScripts = m_componentScripts;
            settings.camera = m_camera;
            settings.platformer = IsPlatformer();
            settings.managedPlayer = m_managedPlayer;
            settings.playerControls = m_playerControls;
            settings.playerScriptRemoved = m_playerScriptRemoved;
            settings.goalScript = m_goalScript;
            settings.amberGrove = m_savedSettings.amberGrove;
        }
        if (!SaveProject(path, settings, false))
        {
            MessageBoxW(m_window, L"Could not create the project. Choose an unused file name in a writable folder.",
                L"Hiro", MB_OK | MB_ICONERROR);
            return;
        }
    }

    // Keep the old project and its viewport active until the new renderer is ready.
    if (!SelectGraphicsApi(settings.graphicsApi))
    {
        LogError("Could not initialize graphics for the selected project.");
        return;
    }
    const bool sameAssetRoot = path.parent_path() == m_projectPath.parent_path();
    m_projectPath = path;
    m_savedSettings = settings;
    m_managedPlayer = settings.managedPlayer;
    m_playerScriptRemoved = settings.playerScriptRemoved;
    m_goalScript = settings.goalScript;
    m_playerControls = settings.playerControls;
    m_camera = settings.camera;
    m_playerSpeedPercent = settings.playerSpeedPercent;
    if (saveAs)
    {
        if (!sameAssetRoot)
            m_assetFolder.clear();
        UpdateProjectControls();
        RefreshAssets();
        LogInfo("Project saved to a new file.");
        return;
    }
    m_assetFolder.clear();
    m_undo.clear();
    m_redo.clear();
    m_sliderEdit.reset();
    m_dragEdit.reset();
    UpdateEditMenu();
    m_backgroundTint = settings.backgroundTint;
    m_primaryMesh = {settings.meshPosition, settings.meshScale, settings.meshRotation, MeshShape::Triangle,
        settings.meshTint, settings.meshName};
    m_extraMeshes = settings.extraMeshes;
    m_playerMesh = settings.playerMesh;
    m_obstacles = settings.obstacleMask;
    m_goalMesh = settings.goalMesh;
    m_checkpointMesh = settings.checkpointMesh;
    m_componentScripts = settings.componentScripts;
    m_sceneSelection = settings.amberGrove ? m_playerMesh + 1 : 0;
    m_cameraSelected = false;
    m_sceneExpanded = true;
    m_platformsExpanded = true;
    SetWindowTextW(m_sceneSearch, L"");
    RefreshSceneList();
    ShowInspectorSelection();
    HandleCommand(Stop);
    UpdateProjectControls();
    RefreshAssets();
    LogInfo(open ? "Project opened." : "Project created.");
}

bool Application::CreateAssetsPanel()
{
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_LISTVIEW_CLASSES};
    if (!InitCommonControlsEx(&controls))
        return false;
    constexpr int top = ToolbarHeight + ViewportHeight;
    const auto control = [&](const wchar_t* kind, const wchar_t* text, DWORD style,
        int x, int y, int width, int height, UINT id)
    {
        return CreateWindowExW(0, kind, text, WS_CHILD | WS_VISIBLE | style,
            x, top + y, width, height, m_window, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id)),
            m_instance, nullptr);
    };
    m_assetLocation = CreateWindowExW(0, L"STATIC", L"Assets", WS_CHILD | WS_VISIBLE | SS_ENDELLIPSIS,
        10, top + 4, 105, 21, m_window, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(AssetsHeadingId)), m_instance, nullptr);
    const HWND add = control(L"BUTTON", L"+ Add", BS_OWNERDRAW, 116, 2, 48, 22, NewScriptMenu);
    const HWND import = control(L"BUTTON", L"Import", BS_OWNERDRAW, 169, 2, 56, 22, ImportAssetFile);
    m_assetUp = control(L"BUTTON", L"Up", BS_OWNERDRAW, 230, 2, 32, 22, AssetUp);
    m_assetSearch = control(L"EDIT", L"", WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL,
        267, 2, AssetsWidth - 277, 22, AssetSearch);
    m_assetFolders = control(L"LISTBOX", nullptr, WS_BORDER | WS_VSCROLL | LBS_NOINTEGRALHEIGHT | LBS_NOTIFY |
        LBS_OWNERDRAWFIXED | LBS_HASSTRINGS,
        10, AssetFoldersTop, DefaultAssetFoldersDivider - 13, ConsoleHeight - 34, AssetFolders);
    m_assets = control(WC_LISTVIEWW, nullptr, WS_TABSTOP | WS_BORDER | LVS_ICON | LVS_AUTOARRANGE |
        LVS_SINGLESEL | LVS_SHAREIMAGELISTS | LVS_NOCOLUMNHEADER | LVS_EDITLABELS,
        DefaultAssetFoldersDivider + 3, AssetFoldersTop, AssetsWidth - DefaultAssetFoldersDivider - 13,
        ConsoleHeight - 34, AssetList);
    if (!m_assetLocation || !add || !import || !m_assetUp || !m_assetSearch || !m_assetFolders || !m_assets)
    {
        LogError("Could not create the assets panel.");
        return false;
    }
    SendMessageW(m_assetSearch, EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(L"Search assets"));
    SendMessageW(m_assetSearch, EM_SETLIMITTEXT, 127, 0);
    ListView_SetBkColor(m_assets, ConsoleBackground);
    ListView_SetTextBkColor(m_assets, CLR_NONE);
    ListView_SetTextColor(m_assets, EditorText);
    ListView_SetExtendedListViewStyle(m_assets, LVS_EX_DOUBLEBUFFER | LVS_EX_FULLROWSELECT);
    ListView_SetIconSpacing(m_assets, 102, 84);
    LVCOLUMNW nameColumn{};
    nameColumn.mask = LVCF_WIDTH;
    nameColumn.cx = AssetsWidth - 145;
    if (ListView_InsertColumn(m_assets, 0, &nameColumn) < 0)
        return false;
    for (std::size_t index = 0; index < m_assetIcons.size(); ++index)
    {
        const bool useSmallIcons = index == 1;
        const int size = useSmallIcons ? 16 : 44;
        const auto icons = ImageList_Create(size, size, ILC_COLOR32 | ILC_MASK, 4, 0);
        m_assetIcons[index] = icons;
        if (!icons)
            continue;
        for (const auto id : {SIID_FOLDER, SIID_DOCNOASSOC})
        {
            SHSTOCKICONINFO icon{sizeof(icon)};
            const bool loaded = SUCCEEDED(SHGetStockIconInfo(id, SHGSI_ICON | (useSmallIcons ? SHGSI_SMALLICON : SHGSI_LARGEICON), &icon));
            ImageList_AddIcon(icons, loaded ? icon.hIcon : LoadIconW(nullptr, IDI_APPLICATION));
            if (loaded)
                DestroyIcon(icon.hIcon);
        }
        if (!AddAssetTypeIcon(icons, size, L"C++", EditorAccent))
            ImageList_AddIcon(icons, LoadIconW(nullptr, IDI_APPLICATION));
        if (!AddAssetTypeIcon(icons, size, L"C#", RGB(166, 156, 255)))
            ImageList_AddIcon(icons, LoadIconW(nullptr, IDI_APPLICATION));
        if (!AddAssetTypeIcon(icons, size, L"IMG", RGB(125, 211, 179)))
            ImageList_AddIcon(icons, LoadIconW(nullptr, IDI_APPLICATION));
        ListView_SetImageList(m_assets, icons, useSmallIcons ? LVSIL_SMALL : LVSIL_NORMAL);
    }
    RefreshAssets();
    return true;
}

std::filesystem::path Application::AssetDirectory() const
{
    const auto root = m_projectPath.parent_path() / L"Assets";
    return m_assetFolder.empty() ? root : root / m_assetFolder;
}

bool Application::CheckAssetDirectory(bool createRoot) const
{
    if (m_projectPath.empty())
        return false;
    auto path = m_projectPath.parent_path() / L"Assets";
    const auto safeDirectory = [](const auto& directory)
    {
        const auto attributes = GetFileAttributesW(directory.c_str());
        return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) &&
            !(attributes & FILE_ATTRIBUTE_REPARSE_POINT);
    };
    if (createRoot && GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES)
        CreateDirectoryW(path.c_str(), nullptr);
    if (!safeDirectory(path))
        return false;
    for (const auto& part : m_assetFolder)
    {
        path /= part;
        if (!safeDirectory(path))
            return false;
    }
    return true;
}

void Application::OpenAsset(int index)
{
    if (index < 0 || static_cast<size_t>(index) >= m_visibleAssets.size())
        return;
    const auto& name = m_visibleAssets[index];
    if (IsAssetFolder(index))
    {
        OpenAssetFolder(m_assetFolder / name);
        return;
    }
    const bool bitmap = _wcsicmp(name.extension().c_str(), L".bmp") == 0;
    if ((AssetFileIcon(name) == 1 && !bitmap) || !CheckAssetDirectory())
        return;
    const auto path = AssetDirectory() / name;
    const DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
        return;
    const auto result = ShellExecuteW(m_window, bitmap ? L"open" : L"edit", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(result) > 32)
        return;
    if (bitmap)
    {
        LogError("Could not open the texture in an image viewer.");
        return;
    }
    // An unregistered edit verb still has a plain-text editor fallback.
    const auto argument = std::format(L"\"{}\"", path.native());
    const auto fallback = ShellExecuteW(m_window, L"open", L"notepad.exe", argument.c_str(), nullptr, SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(fallback) <= 32)
        LogError("Could not open the script in a text editor.");
}

void Application::OpenAssetFolder(const std::filesystem::path& fragment)
{
    const auto previous = m_assetFolder;
    m_assetFolder = fragment;
    if (!fragment.empty() && !CheckAssetDirectory())
        m_assetFolder = previous;
    else
        SetWindowTextW(m_assetSearch, L"");
    RefreshAssets();
}

size_t Application::MeshAtViewportPoint(POINT cursor) const
{
    RECT bounds{};
    GetClientRect(m_viewport, &bounds);
    const auto scene = FitSceneViewport(bounds.right, bounds.bottom);
    if (!PtInRect(&scene, cursor))
        return 0;
    const auto hit = [&](const MeshSettings& mesh)
    {
        // Invert the render transform before testing the source vertices.
        const auto& camera = ProjectCamera();
        const float scale = mesh.scale / 100.0f;
        const float u = ((2.0f * (cursor.x - scene.left) / (scene.right - scene.left) - 1.0f) /
            camera.Zoom() + camera.Center(0) - mesh.position[0] / 100.0f) / scale;
        const float v = ((1.0f - 2.0f * (cursor.y - scene.top) / (scene.bottom - scene.top)) /
            camera.Zoom() + camera.Center(1) - mesh.position[1] / 100.0f) / scale;
        const float angle = mesh.rotation * (std::numbers::pi_v<float> / 180.0f);
        const float x = std::cos(angle) * u + std::sin(angle) * v;
        const float y = (-std::sin(angle) * u + std::cos(angle) * v) / (mesh.heightPercent / 100.0f);
        const auto range = GetMeshRange(mesh.shape);
        for (UINT offset = 0; offset < range.count; offset += 3)
        {
            const auto* vertices = PreviewVertices + range.first + offset;
            bool inside = true;
            for (size_t edge = 0; edge < 3; ++edge)
            {
                const auto& a = vertices[edge].position;
                const auto& b = vertices[(edge + 1) % 3].position;
                if ((b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0]) > 0.0f)
                {
                    inside = false;
                    break;
                }
            }
            if (inside)
                return true;
        }
        return false;
    };

    // Last drawn meshes appear on top, so pick them first where objects overlap.
    auto selected = m_extraMeshes.size() + 1;
    while (selected > 0 && !hit(selected == 1 ? m_primaryMesh : m_extraMeshes[selected - 2]))
        --selected;
    return selected;
}

std::optional<Application::AssetScript> Application::BindableAssetScript(int index) const
{
    if (m_playback != Playback::Stopped || m_previewBuild || !CheckAssetDirectory() ||
        index < 0 || static_cast<size_t>(index) >= m_visibleAssets.size())
        return std::nullopt;
    const auto& file = m_visibleAssets[index];
    const DWORD attributes = GetFileAttributesW((AssetDirectory() / file).c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
        return std::nullopt;
    const bool managed = file.extension() == L".cs";
#ifndef HIRO_ENABLE_CSHARP
    if (managed)
        return std::nullopt;
#endif
    if (m_assetFolder.empty() && (file == L"Player.cpp" || file == L"Player.cs"))
        return IsPlatformer() ? std::optional{AssetScript{false, managed}} : std::nullopt;
    if (m_assetFolder.empty() && (file == L"Goal.cpp" || file == L"Goal.cs"))
        return IsPlatformer() && m_goalMesh >= 0 ? std::optional{AssetScript{true, managed}} : std::nullopt;
    const auto utf8 = (m_assetFolder / file).generic_u8string();
    std::string name(reinterpret_cast<const char*>(utf8.data()), utf8.size());
    if (IsComponentScript(name))
        return AssetScript{false, managed, std::move(name)};
    return std::nullopt;
}

bool Application::CanAttachComponent(size_t selection, const std::string& file) const
{
    if (selection == 0 || selection > m_extraMeshes.size() + 1 || file.empty())
        return false;
    const auto& scripts = m_componentScripts[selection - 1];
    return scripts.size() < 16 && std::ranges::find(scripts, file, &ComponentScript::file) == scripts.end();
}

void Application::AssignAssetScript(const AssetScript& script, size_t selection)
{
    if (!script.file.empty() && !CanAttachComponent(selection, script.file))
        return;
    const auto previous = CurrentSceneEdit();
    m_cameraSelected = false;
    if (!script.file.empty())
    {
        m_componentScripts[selection - 1].push_back({script.file});
        m_sceneSelection = selection;
        LogInfo(std::format("Attached {} to scene object {}.", script.file, selection - 1).c_str());
    }
    else if (script.goal)
    {
        m_goalScript = script.managed ? GoalScript::Managed : GoalScript::Native;
        m_sceneSelection = static_cast<size_t>(m_goalMesh) + 1;
    }
    else
    {
        m_managedPlayer = script.managed;
        m_playerScriptRemoved = false;
        m_sceneSelection = m_playerMesh + 1;
    }
    SyncSceneListSelection();
    ShowInspectorSelection();
    UpdateProjectControls();
    RecordSceneEdit(previous);
    if (script.file.empty())
        LogInfo(script.goal ? (script.managed ? "Assigned Goal.cs." : "Assigned Goal.cpp.") :
            (script.managed ? "Assigned Player.cs to the player." : "Assigned Player.cpp to the player."));
}

size_t Application::ScriptDropTarget(POINT point) const
{
    if (m_playback != Playback::Stopped || m_previewBuild)
        return 0;
    const auto& script = *m_draggedPlayerScript;
    const auto validTarget = [&](size_t selection) -> size_t
    {
        if (!script.file.empty())
            return CanAttachComponent(selection, script.file) ? selection : 0;
        const size_t target = script.goal ? static_cast<size_t>(m_goalMesh + 1) : m_playerMesh + 1;
        return selection == target ? target : 0;
    };
    RECT scene{};
    GetWindowRect(m_sceneList, &scene);
    if (PtInRect(&scene, point))
    {
        POINT local = point;
        ScreenToClient(m_sceneList, &local);
        const auto row = SendMessageW(m_sceneList, LB_ITEMFROMPOINT, 0, MAKELPARAM(local.x, local.y));
        RECT item{};
        if (HIWORD(row) || SendMessageW(m_sceneList, LB_GETITEMRECT, LOWORD(row), reinterpret_cast<LPARAM>(&item)) == LB_ERR ||
            !PtInRect(&item, local))
            return 0;
        const auto selection = SendMessageW(m_sceneList, LB_GETITEMDATA, LOWORD(row), 0);
        return selection > 0 ? validTarget(static_cast<size_t>(selection)) : 0;
    }
    RECT viewport{};
    GetWindowRect(m_viewport, &viewport);
    if (PtInRect(&viewport, point))
    {
        ScreenToClient(m_viewport, &point);
        return validTarget(MeshAtViewportPoint(point));
    }
    RECT inspector{}, viewportBounds{};
    GetWindowRect(m_inspectorTitle, &inspector);
    GetWindowRect(m_viewport, &viewportBounds);
    inspector.bottom = viewportBounds.bottom;
    return PtInRect(&inspector, point) ? validTarget(m_sceneSelection) : 0;
}

void Application::ShowScriptDropHint(bool valid)
{
    SetWindowTextW(m_previewStatus, !m_draggedPlayerScript ? L"" :
        !m_draggedPlayerScript->file.empty() ? (valid ? L"Release to attach component" : L"Drag to a scene object") :
        m_draggedPlayerScript->goal ? (valid ? L"Release to assign to Goal" : L"Drag to Goal") :
        (valid ? L"Release to assign to Player" : L"Drag to Player"));
}

bool Application::HandlePlayerScriptDrag(UINT message, LPARAM lParam)
{
    if (!m_draggedPlayerScript)
        return false;
    if (message == WM_CAPTURECHANGED)
    {
        m_draggedPlayerScript.reset();
        ShowScriptDropHint(false);
        return false;
    }
    if (message != WM_MOUSEMOVE && message != WM_LBUTTONUP)
        return false;

    POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
    ClientToScreen(m_window, &point);
    const size_t target = ScriptDropTarget(point);
    if (message == WM_MOUSEMOVE)
    {
        SetCursor(LoadCursorW(nullptr, target ? IDC_HAND : IDC_NO));
        ShowScriptDropHint(target != 0);
        return true;
    }

    const auto script = *m_draggedPlayerScript;
    m_draggedPlayerScript.reset();
    ShowScriptDropHint(false);
    ReleaseCapture();
    if (target)
        AssignAssetScript(script, target);
    return true;
}

void Application::ShowAssetMenu(POINT point)
{
    if (m_projectPath.empty())
        return;
    const HMENU menu = CreatePopupMenu();
    const HMENU scripts = CreatePopupMenu();
    if (!menu || !scripts)
    {
        LogWin32Error("CreatePopupMenu (New Script)", GetLastError());
        if (menu)
            DestroyMenu(menu);
        if (scripts)
            DestroyMenu(scripts);
        return;
    }
    AppendMenuW(menu, MF_STRING, NewAssetFolder, L"New Folder");
    AppendMenuW(scripts, MF_STRING, NewCSharpScript, L"C# Script");
    AppendMenuW(scripts, MF_STRING, NewCppScript, L"C++ Script");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(scripts), L"New Script");
    const int selected = ListView_GetNextItem(m_assets, -1, LVNI_SELECTED);
    if (IsAssetFolder(selected))
        AppendMenuW(menu, MF_STRING, RenameAssetFolderCommand, L"Rename Folder\tF2");
    else if (selected >= 0 && static_cast<size_t>(selected) < m_visibleAssets.size())
    {
        const auto& asset = m_visibleAssets[selected];
        if (_wcsicmp(asset.extension().c_str(), L".bmp") == 0)
            AppendMenuW(menu, MF_STRING, OpenAssetScript, L"Open Texture");
        else if (AssetFileIcon(asset) != 1)
            AppendMenuW(menu, MF_STRING, OpenAssetScript, L"Open Script");
    }
    if (const auto script = BindableAssetScript(selected))
    {
        if (script->file.empty())
            AppendMenuW(menu, MF_STRING, AssignSelectedAssetScript, script->goal ? L"Assign to Goal" : L"Assign to Player");
        else if (CanAttachComponent(m_sceneSelection, script->file))
            AppendMenuW(menu, MF_STRING, AssignSelectedAssetScript, L"Attach to Selected Object");
    }
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, RefreshAssetList, L"Refresh");
    AppendMenuW(menu, MF_STRING, ToggleAssetsList, m_assetsListView ? L"Show Asset Cards" : L"Show Asset List");
    const auto command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON,
        point.x, point.y, 0, m_window, nullptr);
    DestroyMenu(menu);
    if (command)
        HandleCommand(command);
}

void Application::ShowSceneAddMenu(POINT point)
{
    const HMENU menu = CreatePopupMenu();
    if (!menu)
        return;
    const UINT flags = MF_STRING | (m_playback == Playback::Stopped &&
        m_extraMeshes.size() < MaxSceneMeshes - 1 ? MF_ENABLED : MF_GRAYED);
    AppendMenuW(menu, flags, AddTriangle, L"Add Triangle");
    AppendMenuW(menu, flags, AddQuad, L"Add Plane");
    const auto command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON,
        point.x, point.y, 0, m_window, nullptr);
    DestroyMenu(menu);
    if (command)
        HandleCommand(command);
}

void Application::ImportAsset()
{
    if (m_projectPath.empty())
        return;

    std::wstring filename(32768, L'\0');
    const auto initialDirectory = m_projectPath.parent_path();
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = m_window;
    dialog.lpstrTitle = L"Import Asset";
    dialog.lpstrInitialDir = initialDirectory.c_str();
    dialog.lpstrFilter = L"All files\0*.*\0";
    dialog.lpstrFile = filename.data();
    dialog.nMaxFile = static_cast<DWORD>(filename.size());
    dialog.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&dialog))
    {
        if (const auto error = CommDlgExtendedError(); error != 0)
            LogError(std::format("Could not open the asset picker (0x{:08X}).", error).c_str());
        return;
    }

    const std::filesystem::path source(filename.c_str());
    const auto directory = AssetDirectory();
    if (!CheckAssetDirectory(true))
    {
        LogError("Could not create the project's Assets folder.");
        return;
    }

    // The copy operation itself checks for collisions, including files created while the picker was open.
    const auto destination = directory / source.filename();
    if (!CopyFileW(source.c_str(), destination.c_str(), TRUE))
    {
        const DWORD failure = GetLastError();
        LogWin32Error("Import asset", failure);
        const wchar_t* message = failure == ERROR_FILE_EXISTS || failure == ERROR_ALREADY_EXISTS
            ? L"An asset with that name already exists in this folder."
            : L"Could not import the asset. See the console for details.";
        MessageBoxW(m_window, message, L"Hiro", MB_OK | MB_ICONERROR);
        return;
    }

    RefreshAssets();
    SelectAsset(source.filename().wstring());
    LogInfo("Asset imported.");
}

void Application::CreateAssetFolder()
{
    if (m_projectPath.empty())
        return;
    if (!CheckAssetDirectory(true))
    {
        LogError("Could not open the project's Assets folder.");
        return;
    }
    const auto directory = AssetDirectory();
    for (int number = 1; number <= 1000; ++number)
    {
        const auto name = number == 1 ? std::wstring(L"New Folder") : std::format(L"New Folder {}", number);
        if (CreateDirectoryW((directory / name).c_str(), nullptr))
        {
            OpenAssetFolder(m_assetFolder / name);
            LogInfo("Asset folder created.");
            return;
        }
        const DWORD failure = GetLastError();
        if (failure != ERROR_ALREADY_EXISTS && failure != ERROR_FILE_EXISTS)
        {
            LogWin32Error("Create asset folder", failure);
            return;
        }
    }
    LogError("Could not find an available asset folder name.");
}

bool Application::IsAssetFolder(int index) const
{
    if (index < 0 || static_cast<std::size_t>(index) >= m_visibleAssets.size() || !CheckAssetDirectory())
        return false;
    const auto attributes = GetFileAttributesW((AssetDirectory() / m_visibleAssets[index]).c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) &&
        !(attributes & FILE_ATTRIBUTE_REPARSE_POINT);
}

bool Application::RenameAssetFolder(int index, std::wstring_view name)
{
    if (!IsAssetFolder(index))
        return false;
    if (name.empty() || name == L"." || name == L".." || name.back() == L'.' || name.back() == L' ' ||
        name.find_first_of(L"<>:\"/\\|?*") != name.npos ||
        std::ranges::any_of(name, [](wchar_t character) { return character < L' '; }))
    {
        LogWarning("Enter a valid folder name.");
        return false;
    }
    const auto& previous = m_visibleAssets[index];
    if (previous.native() == name)
        return true;
    const auto directory = AssetDirectory();
    // Rename without replacement so an existing asset can never be overwritten.
    if (!MoveFileExW((directory / previous).c_str(), (directory / std::wstring(name)).c_str(), 0))
    {
        LogWin32Error("Rename asset folder", GetLastError());
        return false;
    }
    LogInfo("Asset folder renamed.");
    PostMessageW(m_window, WM_COMMAND, RefreshAssetList, 0);
    return true;
}

void Application::CreateAssetFile(AssetKind kind)
{
    if (m_projectPath.empty())
        return;

    const auto directory = AssetDirectory();
    if (!CheckAssetDirectory(true))
    {
        LogError("Could not create the project's Assets folder.");
        return;
    }

    const auto root = m_projectPath.parent_path() / L"Assets";
    std::vector<std::wstring> existingNames;
    std::error_code error;
    for (std::filesystem::recursive_directory_iterator entry(root, error), end;
        !error && entry != end; entry.increment(error))
    {
        const auto& path = entry->path();
        const DWORD attributes = GetFileAttributesW(path.c_str());
        if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_REPARSE_POINT))
        {
            entry.disable_recursion_pending();
            continue;
        }
        existingNames.push_back(path.filename().native());
    }
    if (error)
    {
        LogError("Could not list script names in Assets.");
        return;
    }

    for (int number = 1; number <= 1000; ++number)
    {
        const std::string base = "NewScript";
        const std::string name = number == 1 ? base : base + std::to_string(number);
        const std::string filename = name + (kind == AssetKind::CSharp ? ".cs" : ".cpp");
        const std::wstring wideFilename(filename.begin(), filename.end());
        // Moving or creating a script in another folder still uses the same runtime symbol.
        if (std::ranges::any_of(existingNames, [&](const std::wstring& existing)
        {
            return CompareStringOrdinal(existing.c_str(), -1, wideFilename.c_str(), -1, TRUE) == CSTR_EQUAL;
        }))
            continue;
        const auto path = directory / filename;
        const auto source = kind == AssetKind::CSharp
            ? std::format("using Hiro.Engine;\r\n\r\nnamespace Hiro.Components;\r\n\r\npublic static class {}\r\n{{\r\n    public static void BeginPlay(uint objectIndex)\r\n    {{\r\n    }}\r\n}}\r\n", name)
            : std::format("#include <Hiro/Component.h>\r\n\r\nHIRO_BEGIN_PLAY_COMPONENT({})\r\n{{\r\n}}\r\n", name);

        // Claim the name and create the file in one operation so a collision cannot overwrite an asset.
        const HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
            CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
        {
            const DWORD failure = GetLastError();
            if (failure == ERROR_FILE_EXISTS || failure == ERROR_ALREADY_EXISTS)
                continue;
            LogWin32Error("Create asset", failure);
            return;
        }

        DWORD written = 0;
        const BOOL success = WriteFile(file, source.data(), static_cast<DWORD>(source.size()), &written, nullptr);
        const DWORD failure = success ? ERROR_WRITE_FAULT : GetLastError();
        CloseHandle(file);
        if (!success || written != source.size())
        {
            DeleteFileW(path.c_str());
            LogWin32Error("Write asset", failure);
            return;
        }

        RefreshAssets();
        SelectAsset(path.filename().wstring());
        LogInfo(std::format("Created {}.", filename).c_str());
        return;
    }
    LogError("Could not find an available asset name.");
}

void Application::SelectAsset(const std::wstring& name)
{
    LVFINDINFOW find{};
    find.flags = LVFI_STRING;
    find.psz = name.c_str();
    const int index = ListView_FindItem(m_assets, -1, &find);
    if (index >= 0)
    {
        ListView_SetItemState(m_assets, index, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(m_assets, index, FALSE);
    }
}

void Application::RefreshAssets()
{
    auto location = std::filesystem::path(L"Assets");
    if (!m_assetFolder.empty())
        location /= m_assetFolder;
    SetWindowTextW(m_assetLocation, location.generic_wstring().c_str());
    EnableWindow(m_assetUp, !m_assetFolder.empty());

    if (!m_assets || !m_assetFolders || !m_assetSearch)
        return;
    std::vector<std::pair<std::filesystem::path, bool>> entries;
    if (CheckAssetDirectory())
    {
        // Keep paths relative to the project, regardless of the engine's working directory.
        std::error_code error;
        std::filesystem::directory_iterator item(AssetDirectory(), error);
        const std::filesystem::directory_iterator end;
        for (; !error && item != end; item.increment(error))
        {
            const auto attributes = GetFileAttributesW(item->path().c_str());
            if (attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_REPARSE_POINT))
                entries.emplace_back(item->path().filename(), (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0);
        }
        if (error && error != std::errc::no_such_file_or_directory)
        {
            LogError("Could not read the project's Assets folder.");
        }
        std::ranges::sort(entries, [](const auto& a, const auto& b)
        {
            return a.second != b.second ? a.second > b.second : a.first < b.first;
        });
    }

    wchar_t search[128]{};
    GetWindowTextW(m_assetSearch, search, static_cast<int>(std::size(search)));
    const std::wstring_view query(search);
    ListView_DeleteAllItems(m_assets);
    SendMessageW(m_assetFolders, LB_RESETCONTENT, 0, 0);
    m_visibleAssets.clear();
    m_visibleFolders.clear();
    const auto addFolder = [&](const std::filesystem::path& folder, const std::wstring& label)
    {
        const auto index = SendMessageW(m_assetFolders, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
        if (index >= 0)
            m_visibleFolders.push_back(folder);
    };
    addFolder({}, L"Assets");
    if (!m_assetFolder.empty())
        addFolder(m_assetFolder, L"  " + m_assetFolder.filename().wstring());
    for (const auto& [entry, folder] : entries)
    {
        auto name = entry.wstring();
        if (folder)
            addFolder(m_assetFolder / entry, L"  " + name);
        if (!query.empty() && std::search(name.begin(), name.end(), query.begin(), query.end(),
                [](wchar_t a, wchar_t b) { return std::towlower(a) == std::towlower(b); }) == name.end())
            continue;
        LVITEMW card{};
        card.mask = LVIF_TEXT | LVIF_IMAGE;
        card.iItem = static_cast<int>(m_visibleAssets.size());
        card.pszText = name.data();
        card.iImage = folder ? 0 : AssetFileIcon(entry);
        if (ListView_InsertItem(m_assets, &card) >= 0)
            m_visibleAssets.push_back(entry);
    }
}

bool Application::CreateConsolePanel()
{
    constexpr int top = ToolbarHeight + ViewportHeight;
    constexpr int left = AssetsWidth + 10;
    constexpr int width = EditorWidth - left - 10;
    m_consoleLabel = CreateWindowExW(0, L"STATIC", L"Console", WS_CHILD | WS_VISIBLE,
        left, top + 4, 65, 21, m_window, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(ConsoleHeadingId)), m_instance, nullptr);
    const HWND clear = CreateWindowExW(0, L"BUTTON", L"Clear", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        left + 72, top + 2, 48, 22, m_window,
        reinterpret_cast<HMENU>(static_cast<UINT_PTR>(ClearConsole)), m_instance, nullptr);
    m_console = CreateWindowExW(0, L"LISTBOX", nullptr,
        WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | LBS_OWNERDRAWFIXED |
        LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT | LBS_NOSEL,
        left, top + 25, width, ConsoleHeight - 32, m_window,
        reinterpret_cast<HMENU>(static_cast<UINT_PTR>(ConsoleId)), m_instance, nullptr);
    const HWND errors = CreateWindowExW(0, L"BUTTON", L"Errors: 0", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        left + 126, top + 2, 72, 22, m_window,
        reinterpret_cast<HMENU>(static_cast<UINT_PTR>(ToggleConsoleErrors)), m_instance, nullptr);
    const HWND warnings = CreateWindowExW(0, L"BUTTON", L"Warnings: 0", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        left + 204, top + 2, 76, 22, m_window,
        reinterpret_cast<HMENU>(static_cast<UINT_PTR>(ToggleConsoleWarnings)), m_instance, nullptr);
    const HWND copy = CreateWindowExW(0, L"BUTTON", L"Copy", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        left + 286, top + 2, 44, 22, m_window,
        reinterpret_cast<HMENU>(static_cast<UINT_PTR>(CopyConsoleText)), m_instance, nullptr);
    if (!m_consoleLabel || !m_console || !clear || !errors || !warnings || !copy)
    {
        LogError("Could not create the editor console.");
        return false;
    }
    SendMessageW(m_console, LB_SETITEMHEIGHT, 0, ConsoleRowHeight);
    return true;
}

void Application::RefreshConsole(bool force)
{
    const auto history = ReadLogHistory(m_logRevision, force);
    if (!history)
        return;

    // Replace the visible snapshot as one update to avoid repainting once per entry.
    SendMessageW(m_console, WM_SETREDRAW, FALSE, 0);
    SendMessageW(m_console, LB_RESETCONTENT, 0, 0);
    unsigned errors = 0;
    unsigned warnings = 0;
    for (const auto& entry : *history)
    {
        errors += entry.level == LogLevel::Error;
        warnings += entry.level == LogLevel::Warning;
        if (m_consoleFilter && entry.level != *m_consoleFilter)
            continue;
        const std::string line = LogPrefix(entry.level) + entry.message;
        const int size = MultiByteToWideChar(CP_UTF8, 0, line.c_str(), -1, nullptr, 0);
        if (size <= 0)
            continue;
        std::wstring text(static_cast<size_t>(size), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, line.c_str(), -1, text.data(), size);
        const auto index = SendMessageW(m_console, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text.c_str()));
        if (index >= 0)
            SendMessageW(m_console, LB_SETITEMDATA, index, static_cast<LPARAM>(entry.level));
    }
    const auto count = SendMessageW(m_console, LB_GETCOUNT, 0, 0);
    RECT bounds{};
    GetClientRect(m_console, &bounds);
    const auto visibleRows = (bounds.bottom - bounds.top) / ConsoleRowHeight;
    if (count > visibleRows)
        SendMessageW(m_console, LB_SETTOPINDEX, count - visibleRows, 0);
    SendMessageW(m_console, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(m_console, nullptr, TRUE);
    SetDlgItemTextW(m_window, ToggleConsoleErrors, std::format(L"Errors: {}", errors).c_str());
    SetDlgItemTextW(m_window, ToggleConsoleWarnings, std::format(L"Warnings: {}", warnings).c_str());
    InvalidateRect(GetDlgItem(m_window, ToggleConsoleErrors), nullptr, FALSE);
    InvalidateRect(GetDlgItem(m_window, ToggleConsoleWarnings), nullptr, FALSE);
}

void Application::CopyConsole()
{
    RefreshConsole();
    std::wstring text;
    const auto count = SendMessageW(m_console, LB_GETCOUNT, 0, 0);
    for (LRESULT index = 0; index < count; ++index)
    {
        const auto length = SendMessageW(m_console, LB_GETTEXTLEN, index, 0);
        if (length == LB_ERR)
            continue;
        const auto start = text.size();
        text.resize(start + static_cast<size_t>(length) + 1);
        SendMessageW(m_console, LB_GETTEXT, index, reinterpret_cast<LPARAM>(text.data() + start));
        text.resize(start + static_cast<size_t>(length));
        text += L"\r\n";
    }
    if (text.empty())
        return;

    const auto bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL buffer = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!buffer)
    {
        LogError("Could not allocate clipboard text.");
        return;
    }
    void* destination = GlobalLock(buffer);
    if (destination)
    {
        CopyMemory(destination, text.c_str(), bytes);
        GlobalUnlock(buffer);
        if (OpenClipboard(m_window))
        {
            // Windows owns the allocation once it accepts the clipboard data.
            const bool copied = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, buffer);
            CloseClipboard();
            if (copied)
                return;
        }
    }
    GlobalFree(buffer);
    LogError("Could not copy console text to the clipboard.");
}

bool Application::CreateScenePanels()
{
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_BAR_CLASSES};
    if (!InitCommonControlsEx(&controls))
    {
        LogError("Could not initialize the editor trackbars.");
        return false;
    }

    const auto create = [&](const wchar_t* className, const wchar_t* text, DWORD style,
                            int x, int y, int width, int height, UINT id = 0)
    {
        return CreateWindowExW(0, className, text, WS_CHILD | WS_VISIBLE | style,
            x, y, width, height, m_window, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id)),
            m_instance, nullptr);
    };

    constexpr int panelTop = ToolbarHeight + 10;
    constexpr int inspectorLeft = SceneWidth + ViewportWidth + 10;
    const HWND sceneTitle = create(L"STATIC", L"Scene", SS_LEFT, 10, panelTop, SceneWidth - 48, 23, SceneHeadingId);
    m_sceneAdd = create(L"BUTTON", L"+", BS_OWNERDRAW | WS_TABSTOP,
        SceneWidth - 34, panelTop, 24, 22, OpenSceneAddMenu);
    m_sceneSearch = create(L"EDIT", L"", WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL,
        10, panelTop + 26, SceneWidth - 20, 22, SceneSearch);
    m_sceneList = create(L"LISTBOX", nullptr, WS_BORDER | WS_VSCROLL | LBS_NOTIFY |
        LBS_OWNERDRAWFIXED | LBS_HASSTRINGS,
        10, panelTop + 52, SceneWidth - 20, 130, SceneList);
    m_nameField = create(L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL,
        inspectorLeft, panelTop + 26, InspectorWidth - 86, 23);
    m_renameButton = create(L"BUTTON", L"Rename", BS_OWNERDRAW,
        inspectorLeft + InspectorWidth - 80, panelTop + 26, 60, 23, RenameMesh);
    const HWND inspectorTitle = create(L"STATIC", L"Inspector", SS_LEFT,
        inspectorLeft, panelTop, InspectorWidth - 20, 23, InspectorHeadingId);
    m_inspectorTitle = create(L"STATIC", L"Background tint", SS_LEFT,
        inspectorLeft, panelTop + 26, InspectorWidth - 20, 23);
    m_transformHeading = create(L"STATIC", L"Transform", SS_LEFT,
        inspectorLeft, panelTop + 52, InspectorWidth - 20, 18, TransformHeadingId);
    m_inspectorReset = create(L"BUTTON", L"Reset Tint", BS_OWNERDRAW,
        inspectorLeft, panelTop + 158, InspectorWidth - 20, 20, ResetInspector);
    m_inspectorTint = create(L"BUTTON", L"Color", BS_OWNERDRAW,
        inspectorLeft, panelTop + 180, InspectorWidth - 20, 20, OpenTintMenu);
    m_inspectorPlayer = create(L"BUTTON", L"Set as Player", BS_OWNERDRAW,
        inspectorLeft, panelTop + 202, InspectorWidth - 20, 20, SetPlayerMesh);
    m_inspectorObstacle = create(L"BUTTON", L"Obstacle: Off", BS_OWNERDRAW,
        inspectorLeft, panelTop + 224, InspectorWidth - 20, 20, ToggleObstacle);
    m_inspectorGoal = create(L"BUTTON", L"Set as Goal", BS_OWNERDRAW,
        inspectorLeft, panelTop + 246, InspectorWidth - 20, 20, ToggleGoal);
    m_playerScript = create(L"STATIC", L"", SS_LEFTNOWORDWRAP, inspectorLeft,
        panelTop + 202, InspectorWidth - 76, 20, PlayerScript);
    m_removeScript = create(L"BUTTON", L"Remove", BS_OWNERDRAW, inspectorLeft + InspectorWidth - 72,
        panelTop + 202, 52, 20, RemoveScript);
    m_addComponent = create(L"BUTTON", L"+ Add Component", BS_OWNERDRAW | WS_TABSTOP,
        inspectorLeft, panelTop + 324, InspectorWidth - 20, 22, OpenComponentMenu);
    m_componentChoice = create(L"COMBOBOX", nullptr, CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL,
        inspectorLeft, panelTop + 350, InspectorWidth - 133, 150, ComponentChoice);
    m_componentValue = create(L"EDIT", nullptr, WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP,
        inspectorLeft + InspectorWidth - 108, panelTop + 350, 42, 22, ComponentValue);
    const HWND applyComponent = create(L"BUTTON", L"Apply", BS_OWNERDRAW | WS_TABSTOP,
        inspectorLeft + InspectorWidth - 62, panelTop + 350, 42, 22, ApplyComponent);
    if (!sceneTitle || !m_sceneAdd || !m_sceneList || !m_sceneSearch || !m_nameField || !m_renameButton ||
        !inspectorTitle || !m_inspectorTitle || !m_transformHeading || !m_inspectorReset || !m_addComponent ||
        !m_componentChoice || !m_componentValue || !applyComponent ||
        !m_inspectorTint || !m_inspectorPlayer || !m_inspectorObstacle || !m_inspectorGoal || !m_playerScript || !m_removeScript)
    {
        LogError("Could not create the scene and inspector panels.");
        return false;
    }
    SendMessageW(m_nameField, EM_SETLIMITTEXT, MaxMeshNameLength, 0);
    SendMessageW(m_componentValue, EM_SETLIMITTEXT, 8, 0);
    SendMessageW(m_nameField, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Object name"));
    constexpr std::array labels{L"Speed %", L"Jump %", L"Move left", L"Move right", L"Jump key"};
    for (size_t index = 0; index < labels.size(); ++index)
    {
        const int y = panelTop + 223 + static_cast<int>(index) * 20;
        m_playerFieldLabels[index] = create(L"STATIC", labels[index], SS_LEFT, inspectorLeft, y, 75, 19);
        m_playerFields[index] = create(L"EDIT", L"", WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL,
            inspectorLeft + 76, y, InspectorWidth - (index < 2 ? 96 : 124), 20, PlayerSpeedField + static_cast<UINT>(index));
        if (!m_playerFieldLabels[index] || !m_playerFields[index])
            return false;
        SendMessageW(m_playerFields[index], EM_SETLIMITTEXT, 8, 0);
        if (index >= 2)
        {
            m_keyCaptureButtons[index - 2] = create(L"BUTTON", L"\u2328", BS_OWNERDRAW | WS_TABSTOP,
                inspectorLeft + InspectorWidth - 45, y, 25, 20, CaptureLeftKey + static_cast<UINT>(index - 2));
            if (!m_keyCaptureButtons[index - 2])
                return false;
        }
    }
    SendMessageW(m_sceneSearch, EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(L"Search scene"));
    SendMessageW(m_sceneSearch, EM_SETLIMITTEXT, 63, 0);
    RefreshSceneList();

    for (size_t channel = 0; channel < m_inspectorSliders.size(); ++channel)
    {
        const int y = panelTop + 69 + static_cast<int>(channel) * 17;
        m_inspectorLabels[channel] = create(L"STATIC", L"", SS_LEFTNOWORDWRAP,
            inspectorLeft, y, 104, 17);
        m_inspectorNumbers[channel] = create(L"EDIT", L"", WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL,
            inspectorLeft + InspectorWidth - 87, y, 67, 17,
            channel == HeightField ? InspectorNumberHeight : InspectorNumberX + static_cast<UINT>(channel));
        m_inspectorSliders[channel] = create(TRACKBAR_CLASSW, nullptr, TBS_HORZ | TBS_NOTICKS,
            inspectorLeft + 104, y, InspectorWidth - 192, 17);
        if (!m_inspectorLabels[channel] || !m_inspectorSliders[channel] || !m_inspectorNumbers[channel])
        {
            LogError("Could not create a background tint control.");
            return false;
        }
        SendMessageW(m_inspectorNumbers[channel], EM_SETLIMITTEXT, 5, 0);
    }
    ShowInspectorSelection();
    return true;
}

MeshSettings& Application::SelectedMesh()
{
    return m_sceneSelection < 2 ? m_primaryMesh : m_extraMeshes[m_sceneSelection - 2];
}

void Application::RefreshSceneList()
{
    m_sceneSelection = (std::min)(m_sceneSelection, m_extraMeshes.size() + 1);
    wchar_t queryBuffer[64]{};
    GetWindowTextW(m_sceneSearch, queryBuffer, static_cast<int>(std::size(queryBuffer)));
    const std::wstring_view query(queryBuffer);
    SendMessageW(m_sceneList, LB_RESETCONTENT, 0, 0);
    const auto add = [&](const std::wstring& name, LRESULT sceneIndex, const wchar_t* prefix)
    {
        if (!query.empty() && std::search(name.begin(), name.end(), query.begin(), query.end(),
                [](wchar_t a, wchar_t b) { return std::towlower(a) == std::towlower(b); }) == name.end())
            return;
        const auto label = (query.empty() ? prefix : L"") + name;
        const auto row = SendMessageW(m_sceneList, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
        if (row >= 0)
            SendMessageW(m_sceneList, LB_SETITEMDATA, row, sceneIndex);
    };
    add(L"Scene", 0, m_sceneExpanded ? L"\u25BE  \u25C7  " : L"\u25B8  \u25C7  ");
    if (!m_sceneExpanded && query.empty())
    {
        SyncSceneListSelection();
        return;
    }
    const auto isPlatform = [&](size_t index)
    {
        return IsPlatformer() && index != m_playerMesh && static_cast<int>(index) != m_goalMesh &&
            (m_obstacles & (std::uint32_t{1} << index)) != 0;
    };
    const auto addMesh = [&](size_t index, bool nested)
    {
        const auto& mesh = index == 0 ? m_primaryMesh : m_extraMeshes[index - 1];
        const auto name = mesh.name.empty() ?
            (index == 0 ? L"Triangle" : std::format(L"{} {}", mesh.shape == MeshShape::Quad ? L"Quad" : L"Triangle", index + 1)) : mesh.name;
        const auto prefix = index == m_playerMesh && IsPlatformer() ? L"    \u25B3  " :
            static_cast<int>(index) == m_goalMesh ? L"    \u2606  " :
            static_cast<int>(index) == m_checkpointMesh ? L"        \u2691  " :
            nested ? L"        \u25C7  " : L"    \u25C7  ";
        add(static_cast<int>(index) == m_checkpointMesh ? name + L"  [Checkpoint]" : name, index + 1, prefix);
    };
    bool hasPlatforms = false;
    for (size_t index = 0; index <= m_extraMeshes.size(); ++index)
    {
        if (isPlatform(index))
            hasPlatforms = true;
        else if (static_cast<int>(index) != m_goalMesh)
            addMesh(index, false);
    }
    add(L"Camera", CameraRow, L"    \u25A3  ");
    if (hasPlatforms)
    {
        if (query.empty())
            add(L"Platforms", PlatformsGroup, m_platformsExpanded ? L"    \u25BE  " : L"    \u25B8  ");
        if (m_platformsExpanded || !query.empty())
        {
            for (size_t index = 0; index <= m_extraMeshes.size(); ++index)
                if (isPlatform(index))
                    addMesh(index, query.empty());
        }
    }
    if (m_goalMesh >= 0)
        addMesh(static_cast<size_t>(m_goalMesh), false);
    SyncSceneListSelection();
}

bool Application::ToggleSceneGroup(std::optional<bool> expanded)
{
    const auto row = SendMessageW(m_sceneList, LB_GETCURSEL, 0, 0);
    if (row < 0 || GetWindowTextLengthW(m_sceneSearch) != 0)
        return false;
    const auto item = SendMessageW(m_sceneList, LB_GETITEMDATA, row, 0);
    if (item != 0 && item != PlatformsGroup)
        return false;
    auto& state = item == 0 ? m_sceneExpanded : m_platformsExpanded;
    state = expanded.value_or(!state);
    RefreshSceneList();
    // Keep keyboard focus on the group so the next press can expand it again.
    SendMessageW(m_sceneList, LB_SETCURSEL, row, 0);
    return true;
}

void Application::SyncSceneListSelection()
{
    const auto count = SendMessageW(m_sceneList, LB_GETCOUNT, 0, 0);
    for (LRESULT row = 0; row < count; ++row)
    {
        if (SendMessageW(m_sceneList, LB_GETITEMDATA, row, 0) ==
            (m_cameraSelected ? CameraRow : static_cast<LRESULT>(m_sceneSelection)))
        {
            SendMessageW(m_sceneList, LB_SETCURSEL, row, 0);
            return;
        }
    }
    SendMessageW(m_sceneList, LB_SETCURSEL, -1, 0);
}

void Application::ShowInspectorSelection()
{
    SetKeyCapture(-1);
    SetWindowTextW(m_inspectorTitle, m_cameraSelected ? L"Camera" : L"Inspector");
    ShowWindow(m_inspectorTitle, m_sceneSelection == 0 ? SW_SHOW : SW_HIDE);
    ShowWindow(m_transformHeading, m_sceneSelection == 0 ? SW_HIDE : SW_SHOW);
    ShowWindow(m_nameField, m_sceneSelection == 0 ? SW_HIDE : SW_SHOW);
    ShowWindow(m_renameButton, m_sceneSelection == 0 ? SW_HIDE : SW_SHOW);
    if (m_sceneSelection != 0)
        SetWindowTextW(m_nameField, SelectedMesh().name.c_str());
    ShowWindow(m_inspectorObstacle, m_sceneSelection == 0 ? SW_HIDE : SW_SHOW);
    ShowWindow(m_inspectorGoal, m_sceneSelection == 0 ? SW_HIDE : SW_SHOW);
    if (m_sceneSelection != 0)
    {
        const bool solid = (m_obstacles & (std::uint32_t{1} << (m_sceneSelection - 1))) != 0;
        SetWindowTextW(m_inspectorObstacle, solid ? L"Obstacle: On" : L"Obstacle: Off");
        SetWindowTextW(m_inspectorGoal, m_goalMesh == static_cast<int>(m_sceneSelection - 1) ?
            L"Clear Goal" : L"Set as Goal");
    }
    ShowWindow(m_inspectorPlayer, m_sceneSelection == 0 ? SW_HIDE : SW_SHOW);
    const bool playerSelected = m_sceneSelection == m_playerMesh + 1;
    const bool goalSelected = m_goalMesh >= 0 && m_sceneSelection == static_cast<size_t>(m_goalMesh) + 1;
    const bool showFields = playerSelected && IsPlatformer();
    const bool showScript = (playerSelected || goalSelected) && IsPlatformer();
    ShowWindow(m_addComponent, m_sceneSelection != 0 ? SW_SHOW : SW_HIDE);
    const auto previousComponent = SendMessageW(m_componentChoice, CB_GETCURSEL, 0, 0);
    SendMessageW(m_componentChoice, CB_RESETCONTENT, 0, 0);
    bool hasComponents = false;
    if (m_sceneSelection != 0)
    {
        const auto& scripts = m_componentScripts[m_sceneSelection - 1];
        const auto label = scripts.empty() ? std::wstring(L"+ Add Component") :
            std::format(L"+ Add Component ({})", scripts.size());
        SetWindowTextW(m_addComponent, label.c_str());
        hasComponents = !scripts.empty();
        for (const auto& script : scripts)
        {
            const std::wstring name(script.file.begin(), script.file.end());
            SendMessageW(m_componentChoice, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name.c_str()));
        }
        if (hasComponents)
            SendMessageW(m_componentChoice, CB_SETCURSEL,
                std::clamp<LRESULT>(previousComponent, 0, scripts.size() - 1), 0);
    }
    for (const HWND control : {m_componentChoice, m_componentValue, GetDlgItem(m_window, ApplyComponent)})
        ShowWindow(control, hasComponents ? SW_SHOW : SW_HIDE);
    RefreshComponentValue();
    if (showFields)
    {
        ShowWindow(m_inspectorGoal, SW_HIDE);
        ShowWindow(m_inspectorPlayer, SW_HIDE);
        ShowWindow(m_inspectorObstacle, SW_HIDE);
    }
    else if (showScript)
        ShowWindow(m_inspectorPlayer, SW_HIDE);
    ShowWindow(m_playerScript, showScript ? SW_SHOW : SW_HIDE);
    ShowWindow(m_removeScript, showScript ? SW_SHOW : SW_HIDE);
    EnableWindow(m_removeScript, m_playback == Playback::Stopped &&
        (playerSelected ? !m_playerScriptRemoved : m_goalScript != GoalScript::None));
    for (size_t index = 0; index < m_playerFields.size(); ++index)
    {
        ShowWindow(m_playerFieldLabels[index], showFields ? SW_SHOW : SW_HIDE);
        ShowWindow(m_playerFields[index], showFields ? SW_SHOW : SW_HIDE);
    }
    for (const HWND button : m_keyCaptureButtons)
        ShowWindow(button, showFields ? SW_SHOW : SW_HIDE);
    if (showFields)
        RefreshPlayerFields();
    else if (showScript)
    {
        const bool managed = m_goalScript == GoalScript::Managed ||
            (m_goalScript == GoalScript::FollowPlayer && m_managedPlayer);
        SetWindowTextW(m_playerScript, m_goalScript == GoalScript::None ? L"  Drop Goal script" :
            managed ? L"  </>   Goal.cs" : L"  </>   Goal.cpp");
    }
    EnableWindow(m_inspectorGoal, m_sceneSelection != 0 && !playerSelected && m_playback == Playback::Stopped);
    SetWindowTextW(m_inspectorPlayer, playerSelected ? L"Player Mesh" : L"Set as Player");
    EnableWindow(m_inspectorPlayer, !playerSelected && m_playback == Playback::Stopped);
    ShowWindow(m_inspectorTint, m_sceneSelection == 0 ? SW_HIDE : SW_SHOW);
    if (m_sceneSelection != 0)
    {
        const auto tint = SelectedMesh().tint;
        const wchar_t* name = L"Custom";
        for (const auto& preset : TintPresets)
            if (preset.color == tint)
                name = preset.name;
        const auto label = std::format(L"Color: {}  #{:02X}{:02X}{:02X}", name,
            GetRValue(tint), GetGValue(tint), GetBValue(tint));
        SetWindowTextW(m_inspectorTint, label.c_str());
    }
    for (const HMENU menu : {m_editMenu, m_sceneMenu})
    {
        const bool capacity = m_extraMeshes.size() < MaxSceneMeshes - 1;
        EnableMenuItem(menu, AddTriangle, MF_BYCOMMAND | (capacity ? MF_ENABLED : MF_GRAYED));
        EnableMenuItem(menu, AddQuad, MF_BYCOMMAND | (capacity ? MF_ENABLED : MF_GRAYED));
        EnableMenuItem(menu, DuplicateMesh, MF_BYCOMMAND | (m_sceneSelection != 0 && capacity ? MF_ENABLED : MF_GRAYED));
        EnableMenuItem(menu, RemoveTriangle, MF_BYCOMMAND | (m_sceneSelection > 1 ? MF_ENABLED : MF_GRAYED));
    }
    SetWindowTextW(m_inspectorReset, m_cameraSelected ? L"Reset Camera" :
        m_sceneSelection != 0 ? L"Reset Transform" : L"Reset Tint");

    // Both properties reuse the controls, but retain separate values in project state.
    const size_t count = m_sceneSelection == 0 ? m_backgroundTint.size() :
        SelectedMesh().shape == MeshShape::Quad ? m_inspectorSliders.size() : HeightField;
    // Mesh transforms use typed numeric fields. Keep sliders for tuning tint and camera.
    for (size_t index = 0; index < m_inspectorSliders.size(); ++index)
    {
        ShowWindow(m_inspectorSliders[index],
            m_sceneSelection == 0 && index < m_backgroundTint.size() ? SW_SHOW : SW_HIDE);
        ShowWindow(m_inspectorLabels[index], index < count ? SW_SHOW : SW_HIDE);
        ShowWindow(m_inspectorNumbers[index], index < count ? SW_SHOW : SW_HIDE);
    }
    for (size_t index = 0; index < count; ++index)
    {
        const bool scale = index == SelectedMesh().position.size();
        const bool rotation = index == RotationField;
        const bool height = index == HeightField;
        int minimum = m_sceneSelection == 0 ? 0 : height ? 5 : scale ? MinMeshScale : rotation ? -MaxMeshRotation : -MaxPositionPercent;
        int maximum = m_sceneSelection == 0 ? MaxTintPercent : height ? 200 : scale ? MaxMeshScale : rotation ? MaxMeshRotation : MaxPositionPercent;
        int value = m_sceneSelection == 0 ? m_backgroundTint[index] : height ? SelectedMesh().heightPercent :
            scale ? SelectedMesh().scale : rotation ? SelectedMesh().rotation : SelectedMesh().position[index];
        if (m_cameraSelected)
        {
            minimum = scale ? Camera2D::MinZoom : -Camera2D::CenterLimit;
            maximum = scale ? Camera2D::MaxZoom : Camera2D::CenterLimit;
            value = scale ? m_camera.zoomPercent : m_camera.position[index];
        }
        SendMessageW(m_inspectorSliders[index], TBM_SETRANGEMIN, FALSE, minimum);
        SendMessageW(m_inspectorSliders[index], TBM_SETRANGEMAX, FALSE, maximum);
        SendMessageW(m_inspectorSliders[index], TBM_SETPOS, TRUE, value);
    }
    ReadInspectorValues();
}

namespace
{
constexpr std::array PlayerKeyNames{
    std::pair{0, L"Auto"}, std::pair{VK_LEFT, L"Left"}, std::pair{VK_RIGHT, L"Right"},
    std::pair{VK_UP, L"Up"}, std::pair{VK_DOWN, L"Down"}, std::pair{VK_SPACE, L"Space"}
};
}

void Application::RefreshPlayerFields()
{
    SetWindowTextW(m_playerScript, m_playerScriptRemoved ? L"  Drop Player script" :
        m_managedPlayer ? L"  </>   Player.cs" : L"  </>   Player.cpp");
    SetWindowTextW(m_playerFields[0], std::to_wstring(m_playerSpeedPercent).c_str());
    SetWindowTextW(m_playerFields[1], std::to_wstring(m_playerControls.jumpHeightPercent).c_str());
    for (size_t index = 0; index < m_playerControls.keys.size(); ++index)
    {
        const int key = m_playerControls.keys[index];
        const auto named = std::ranges::find(PlayerKeyNames, key, &std::pair<int, const wchar_t*>::first);
        const wchar_t character[]{static_cast<wchar_t>(key), L'\0'};
        SetWindowTextW(m_playerFields[index + 2], named == PlayerKeyNames.end() ? character : named->second);
    }
}

bool Application::HasPlayerFieldFocus() const
{
    const HWND focus = GetFocus();
    return focus && std::ranges::find(m_playerFields, focus) != m_playerFields.end();
}

void Application::SetKeyCapture(int index)
{
    if (m_keyCapture >= 0)
        SetWindowTextW(m_keyCaptureButtons[m_keyCapture], L"\u2328");
    m_keyCapture = index;
    if (index >= 0)
    {
        GameplayKeyboard.Clear();
        SetFocus(m_keyCaptureButtons[index]);
        SetWindowTextW(m_keyCaptureButtons[index], L"...");
    }
}

void Application::ApplyPlayerFields()
{
    ReadPlayerFields();
    RefreshPlayerFields();
    UpdateProjectControls();
}

void Application::ReadPlayerFields()
{
    if (!IsPlatformer() || !IsWindowVisible(m_playerFields[0]))
        return;
    BOOL speedValid{}, jumpValid{};
    const auto speed = GetDlgItemInt(m_window, PlayerSpeedField, &speedValid, FALSE);
    const auto jump = GetDlgItemInt(m_window, PlayerJumpField, &jumpValid, FALSE);
    if (speedValid && speed >= 25 && speed <= 300)
        m_playerSpeedPercent = static_cast<int>(speed);
    if (jumpValid && jump >= 25 && jump <= 300)
        m_playerControls.jumpHeightPercent = static_cast<int>(jump);
    for (size_t index = 0; index < m_playerControls.keys.size(); ++index)
    {
        wchar_t text[9]{};
        const int size = GetWindowTextW(m_playerFields[index + 2], text, static_cast<int>(std::size(text)));
        const auto named = std::ranges::find_if(PlayerKeyNames, [&](const auto& entry)
        {
            return CompareStringOrdinal(text, size, entry.second, -1, TRUE) == CSTR_EQUAL;
        });
        if (named != PlayerKeyNames.end())
            m_playerControls.keys[index] = named->first;
        else if (size == 1 && IsPlayerKey(static_cast<int>(std::towupper(text[0]))))
            m_playerControls.keys[index] = static_cast<int>(std::towupper(text[0]));
    }
}

void Application::ReadInspectorValues()
{
    constexpr std::array cameraLabels{L"Center X (%)", L"Center Y (%)", L"Zoom (%)"};
    const size_t count = m_sceneSelection == 0 ? m_backgroundTint.size() :
        SelectedMesh().shape == MeshShape::Quad ? m_inspectorSliders.size() : HeightField;
    for (size_t index = 0; index < count; ++index)
    {
        const int value = static_cast<int>(SendMessageW(m_inspectorSliders[index], TBM_GETPOS, 0, 0));
        if (m_cameraSelected)
        {
            if (index < m_camera.position.size())
                m_camera.position[index] = value;
            else
                m_camera.zoomPercent = value;
        }
        else if (m_sceneSelection == 0)
            m_backgroundTint[index] = value;
        else if (index == SelectedMesh().position.size())
            SelectedMesh().scale = value;
        else if (index == RotationField)
            SelectedMesh().rotation = value;
        else if (index == HeightField)
            SelectedMesh().heightPercent = value;
        else
            SelectedMesh().position[index] = value;
        const auto label = std::format(L"{} ({})", m_sceneSelection != 0 ? TransformLabels[index] : ColorChannels[index],
            index == RotationField ? L"\u00B0" : L"%");
        SetWindowTextW(m_inspectorLabels[index], m_cameraSelected ? cameraLabels[index] : label.c_str());
        SetWindowTextW(m_inspectorNumbers[index], std::to_wstring(value).c_str());
    }
    if (m_cameraSelected)
        UpdateProjectControls();
}

void Application::ApplyInspectorNumber(std::size_t index)
{
    if (IsPreviewActive() || !(GetWindowLongPtrW(m_inspectorNumbers[index], GWL_STYLE) & WS_VISIBLE))
        return;
    wchar_t text[8]{};
    GetWindowTextW(m_inspectorNumbers[index], text, static_cast<int>(std::size(text)));
    wchar_t* end = nullptr;
    const long value = std::wcstol(text, &end, 10);
    const auto current = SendMessageW(m_inspectorSliders[index], TBM_GETPOS, 0, 0);
    if (end == text || *end != L'\0' || value == current)
    {
        SetWindowTextW(m_inspectorNumbers[index], std::to_wstring(current).c_str());
        return;
    }
    const auto previous = CurrentSceneEdit();
    const auto minimum = SendMessageW(m_inspectorSliders[index], TBM_GETRANGEMIN, 0, 0);
    const auto maximum = SendMessageW(m_inspectorSliders[index], TBM_GETRANGEMAX, 0, 0);
    SendMessageW(m_inspectorSliders[index], TBM_SETPOS, TRUE, std::clamp<LRESULT>(value, minimum, maximum));
    ReadInspectorValues();
    RecordSceneEdit(previous);
}

Application::SceneEdit Application::CurrentSceneEdit() const
{
    return {m_backgroundTint, m_primaryMesh, m_extraMeshes, m_playerMesh, m_obstacles, m_goalMesh, m_checkpointMesh,
        m_managedPlayer, m_playerScriptRemoved, m_goalScript, m_componentScripts, m_camera};
}

void Application::RefreshComponentValue()
{
    const auto index = SendMessageW(m_componentChoice, CB_GETCURSEL, 0, 0);
    if (m_sceneSelection != 0 && index >= 0)
        SetWindowTextW(m_componentValue, std::to_wstring(m_componentScripts[m_sceneSelection - 1][index].value).c_str());
}

void Application::ApplyComponentValue()
{
    const auto index = SendMessageW(m_componentChoice, CB_GETCURSEL, 0, 0);
    if (m_sceneSelection == 0 || index < 0 || m_playback != Playback::Stopped || m_previewBuild)
        return;
    wchar_t text[10]{};
    GetWindowTextW(m_componentValue, text, static_cast<int>(std::size(text)));
    wchar_t* end = nullptr;
    const long parsed = std::wcstol(text, &end, 10);
    if (end != text && *end == L'\0' && parsed >= -ComponentValueLimit && parsed <= ComponentValueLimit)
    {
        const auto previous = CurrentSceneEdit();
        m_componentScripts[m_sceneSelection - 1][index].value = static_cast<int>(parsed);
        RecordSceneEdit(previous);
    }
    RefreshComponentValue();
}

void Application::SetSelectedTint(COLORREF tint)
{
    const auto previous = CurrentSceneEdit();
    SelectedMesh().tint = tint;
    ShowInspectorSelection();
    RecordSceneEdit(previous);
}

void Application::UpdateEditMenu() const
{
    const bool editable = m_playback == Playback::Stopped;
    EnableMenuItem(m_editMenu, UndoScene, MF_BYCOMMAND | (editable && !m_undo.empty() ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(m_editMenu, RedoScene, MF_BYCOMMAND | (editable && !m_redo.empty() ? MF_ENABLED : MF_GRAYED));
}

void Application::RecordSceneEdit(SceneEdit previous)
{
    if (previous == CurrentSceneEdit())
        return;
    constexpr size_t historyLimit = 100;
    if (m_undo.size() == historyLimit)
        m_undo.pop_front();
    m_undo.push_back(previous);
    m_redo.clear();
    UpdateEditMenu();
}

void Application::RestoreSceneEdit(bool redo)
{
    auto& source = redo ? m_redo : m_undo;
    auto& destination = redo ? m_undo : m_redo;
    if (source.empty())
        return;
    destination.push_back(CurrentSceneEdit());
    const auto edit = source.back();
    source.pop_back();
    m_backgroundTint = edit.tint;
    m_primaryMesh = edit.primary;
    m_extraMeshes = edit.extra;
    m_playerMesh = edit.player;
    m_obstacles = edit.obstacles;
    m_goalMesh = edit.goal;
    m_checkpointMesh = edit.checkpoint;
    m_componentScripts = edit.componentScripts;
    m_camera = edit.camera;
    m_managedPlayer = edit.managedPlayer;
    m_playerScriptRemoved = edit.playerScriptRemoved;
    m_goalScript = edit.goalScript;
    RefreshSceneList();
    ShowInspectorSelection();
    UpdateEditMenu();
}

bool Application::SelectGraphicsApi(GraphicsApi api)
{
    if (m_renderer && m_api == api)
        return true;

    // A separate child window lets a new swap chain initialize before the old one is released.
    if (api == GraphicsApi::OpenGL)
    {
        WNDCLASSW viewportClass{};
        viewportClass.style = CS_OWNDC;
        viewportClass.lpfnWndProc = DefWindowProcW;
        viewportClass.hInstance = m_instance;
        viewportClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        viewportClass.lpszClassName = OpenGLViewportClass;
        if (!RegisterClassW(&viewportClass) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        {
            LogWin32Error("Register OpenGL viewport", GetLastError());
            return false;
        }
    }
    const HWND viewport = CreateWindowExW(0, api == GraphicsApi::OpenGL ? OpenGLViewportClass : L"STATIC",
        nullptr, WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
        SceneWidth, ToolbarHeight, ViewportWidth, ViewportHeight, m_window, nullptr, m_instance, nullptr);
    if (!viewport)
    {
        LogWin32Error("CreateWindowExW (viewport)", GetLastError());
        return false;
    }

    auto renderer = CreateRenderer(api, viewport);
    if (!renderer || !SetWindowSubclass(viewport, ViewportProc, 1, reinterpret_cast<DWORD_PTR>(this)))
    {
        DestroyWindow(viewport);
        return false;
    }

    m_renderer = std::move(renderer);
    if (m_viewport)
        DestroyWindow(m_viewport);
    m_viewport = viewport;
    m_api = api;
    LayoutEditor();
    ShowWindow(m_viewport, SW_SHOW);
    const UINT selected = api == GraphicsApi::Vulkan ? 3 : api == GraphicsApi::OpenGL ? 2 :
        api == GraphicsApi::Direct3D12 ? 1 : 0;
    CheckMenuRadioItem(m_graphicsMenu, 0, GetMenuItemCount(m_graphicsMenu) - 1, selected, MF_BYPOSITION);
    LogInfo(api == GraphicsApi::Vulkan ? "Editor viewport uses Vulkan." :
        api == GraphicsApi::OpenGL ? "Editor viewport uses OpenGL." :
        api == GraphicsApi::Direct3D11 ? "Editor viewport uses DirectX 11." : "Editor viewport uses DirectX 12.");
    return true;
}

bool Application::ZoomViewportAt(POINT screenPoint, int wheelDelta)
{
    if (IsPreviewActive() || m_dragEdit || m_cameraPanOrigin || !m_viewport)
        return false;
    ScreenToClient(m_viewport, &screenPoint);
    RECT bounds{};
    GetClientRect(m_viewport, &bounds);
    const auto scene = FitSceneViewport(bounds.right, bounds.bottom);
    if (!PtInRect(&scene, screenPoint))
        return false;

    constexpr int zoomPerNotch = 10;
    const int next = std::clamp(m_camera.zoomPercent + MulDiv(wheelDelta, zoomPerNotch, WHEEL_DELTA),
        Camera2D::MinZoom, Camera2D::MaxZoom);
    if (next == m_camera.zoomPercent)
        return true;
    const std::array clip{
        2.0f * (screenPoint.x - scene.left) / (scene.right - scene.left) - 1.0f,
        1.0f - 2.0f * (screenPoint.y - scene.top) / (scene.bottom - scene.top)};
    // Preserve the world point under the cursor, subject to the saved camera bounds.
    const float centerAdjustment = 100.0f / m_camera.Zoom() - 10000.0f / next;
    for (std::size_t axis = 0; axis < clip.size(); ++axis)
        m_camera.position[axis] = std::clamp(m_camera.position[axis] +
            static_cast<int>(std::lround(clip[axis] * centerAdjustment)), -Camera2D::CenterLimit, Camera2D::CenterLimit);
    m_camera.zoomPercent = next;
    UpdateProjectControls();
    return true;
}

LRESULT CALLBACK Application::ViewportProc(HWND window, UINT message, WPARAM wParam,
    LPARAM lParam, UINT_PTR subclass, DWORD_PTR data)
{
    auto& app = *reinterpret_cast<Application*>(data);
    if (message == WM_NCHITTEST)
        return HTCLIENT;
    const POINT cursor{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
    if (message == WM_MOUSEWHEEL && app.ZoomViewportAt(cursor, GET_WHEEL_DELTA_WPARAM(wParam)))
        return 0;
    if (message == WM_MBUTTONDOWN && !app.IsPreviewActive() && !app.m_dragEdit && !GetCapture())
    {
        RECT bounds{};
        GetClientRect(window, &bounds);
        const auto scene = FitSceneViewport(bounds.right, bounds.bottom);
        if (PtInRect(&scene, cursor))
        {
            SetCapture(window);
            if (GetCapture() == window)
            {
                app.m_dragStart = cursor;
                app.m_cameraPanOrigin = app.m_camera.position;
                SetCursor(LoadCursorW(nullptr, IDC_SIZEALL));
            }
            return 0;
        }
    }
    if (app.m_cameraPanOrigin)
    {
        if (message == WM_CAPTURECHANGED)
            app.m_cameraPanOrigin.reset();
        else if (message == WM_MOUSEMOVE || message == WM_MBUTTONUP)
        {
            RECT bounds{};
            GetClientRect(window, &bounds);
            const auto scene = FitSceneViewport(bounds.right, bounds.bottom);
            if (scene.right > scene.left && scene.bottom > scene.top)
            {
                const float zoom = app.m_camera.Zoom();
                const auto origin = *app.m_cameraPanOrigin;
                const auto shift = [zoom](int pixels, int extent)
                {
                    return static_cast<int>(std::lround(200.0 * pixels / extent / zoom));
                };
                app.m_camera.position = {
                    std::clamp(origin[0] + shift(app.m_dragStart.x - cursor.x, scene.right - scene.left),
                        -Camera2D::CenterLimit, Camera2D::CenterLimit),
                    std::clamp(origin[1] + shift(cursor.y - app.m_dragStart.y, scene.bottom - scene.top),
                        -Camera2D::CenterLimit, Camera2D::CenterLimit)};
                SetCursor(LoadCursorW(nullptr, IDC_SIZEALL));
            }
            if (message == WM_MBUTTONUP)
                ReleaseCapture();
            return 0;
        }
        else if (message == WM_LBUTTONDOWN || message == WM_LBUTTONUP)
            return 0;
    }
    if (message == WM_LBUTTONDOWN)
    {
        if (app.m_playback != Playback::Stopped)
        {
            if (app.IsPlaying())
                SetFocus(window);
            return 0;
        }
        RECT bounds{};
        GetClientRect(window, &bounds);
        const auto scene = FitSceneViewport(bounds.right, bounds.bottom);
        if (!PtInRect(&scene, cursor))
            return 0;
        size_t selected = 0;
        app.m_dragAxis = DragAxis::Free;
        if (app.m_sceneSelection != 0)
        {
            const auto& position = app.SelectedMesh().position;
            const auto& camera = app.ProjectCamera();
            const float x = (position[0] / 100.0f - camera.Center(0)) * camera.Zoom();
            const float y = (position[1] / 100.0f - camera.Center(1)) * camera.Zoom();
            const float right = cursor.x - (scene.left + (1.0f + x) * (scene.right - scene.left) / 2.0f);
            const float up = scene.top + (1.0f - y) * (scene.bottom - scene.top) / 2.0f - cursor.y;
            if (right > MoveHandleHitWidth && right <= MoveHandleLength + MoveHandleHitWidth && std::abs(up) <= MoveHandleHitWidth)
                app.m_dragAxis = DragAxis::Horizontal;
            else if (up > MoveHandleHitWidth && up <= MoveHandleLength + MoveHandleHitWidth && std::abs(right) <= MoveHandleHitWidth)
                app.m_dragAxis = DragAxis::Vertical;
        }
        if (app.m_dragAxis != DragAxis::Free)
            selected = app.m_sceneSelection;
        else
            selected = app.MeshAtViewportPoint(cursor);
        if (selected == 0)
            return 0;
        app.m_sceneSelection = selected;
        app.m_cameraSelected = false;
        app.SyncSceneListSelection();
        app.ShowInspectorSelection();
        app.m_dragStart = cursor;
        app.m_dragPosition = app.SelectedMesh().position;
        SetCapture(window);
        if (GetCapture() == window)
            app.m_dragEdit = app.CurrentSceneEdit();
        return 0;
    }
    // Capture loss also ends a gesture, including interruption by another window.
    if (message == WM_CAPTURECHANGED && app.m_dragEdit)
    {
        app.RecordSceneEdit(*app.m_dragEdit);
        app.m_dragEdit.reset();
    }
    if ((message == WM_MOUSEMOVE || message == WM_LBUTTONUP) && GetCapture() == window)
    {
        RECT bounds{};
        GetClientRect(window, &bounds);
        const auto scene = FitSceneViewport(bounds.right, bounds.bottom);
        const LONG width = scene.right - scene.left;
        const LONG height = scene.bottom - scene.top;
        if (width <= 0 || height <= 0)
        {
            ReleaseCapture();
            return 0;
        }
        LONG horizontal = cursor.x - app.m_dragStart.x;
        LONG vertical = app.m_dragStart.y - cursor.y;
        if (app.m_dragAxis == DragAxis::Horizontal)
            vertical = 0;
        else if (app.m_dragAxis == DragAxis::Vertical)
            horizontal = 0;
        else if (wParam & MK_SHIFT)
        {
            // Choose the dominant screen axis before converting to scene coordinates.
            if (std::abs(horizontal) >= std::abs(vertical))
                vertical = 0;
            else
                horizontal = 0;
        }
        const float zoom = app.ProjectCamera().Zoom();
        const int dx = static_cast<int>(std::lround(200.0 * horizontal / width / zoom));
        const int dy = static_cast<int>(std::lround(200.0 * vertical / height / zoom));
        const bool snap = app.m_snapToViewportGrid || (wParam & MK_CONTROL);
        const auto moveAxis = [snap](int original, int delta)
        {
            int position = original + delta;
            // Keep the starting position on an axis that did not move.
            if (snap && delta != 0)
                position = static_cast<int>(std::lround(position / static_cast<double>(ViewportGridStep))) * ViewportGridStep;
            return std::clamp(position, -MaxPositionPercent, MaxPositionPercent);
        };
        const std::array position{moveAxis(app.m_dragPosition[0], dx), moveAxis(app.m_dragPosition[1], dy)};
        if (position != app.SelectedMesh().position)
        {
            app.SelectedMesh().position = position;
            app.ShowInspectorSelection();
        }
        if (message == WM_LBUTTONUP)
            ReleaseCapture();
        return 0;
    }
    if (message == WM_NCDESTROY)
        RemoveWindowSubclass(window, ViewportProc, subclass);
    return DefSubclassProc(window, message, wParam, lParam);
}

void Application::Show(int showCommand) const
{
    ShowWindow(m_window, showCommand);
}

void Application::StartReloadedPreview()
{
    m_skipPreviewBuild = true;
    HandleCommand(Play);
    m_skipPreviewBuild = false;
}

bool Application::TranslateShortcut(MSG& message)
{
    if (message.message == WM_SYSKEYDOWN && (message.lParam & (1L << 29)))
    {
        for (UINT index = 0; index < MenuLabels.size(); ++index)
        {
            if (message.wParam == MenuLabels[index][0])
            {
                OpenToolbarMenu(index);
                return true;
            }
        }
    }
    if (message.hwnd == m_componentValue && message.message == WM_KEYDOWN && message.wParam == VK_RETURN)
    {
        ApplyComponentValue();
        return true;
    }
    if (message.hwnd == m_sceneList && message.message == WM_KEYDOWN)
    {
        if ((message.wParam == VK_RETURN || message.wParam == VK_SPACE) && ToggleSceneGroup())
            return true;
        if ((message.wParam == VK_LEFT || message.wParam == VK_RIGHT) &&
            ToggleSceneGroup(message.wParam == VK_RIGHT))
            return true;
    }
    if (message.message == WM_KEYDOWN && m_sceneSelection != 0 && m_playback == Playback::Stopped)
    {
        if (message.hwnd == m_sceneList && message.wParam == VK_F2)
        {
            SetFocus(m_nameField);
            SendMessageW(m_nameField, EM_SETSEL, 0, -1);
            return true;
        }
        if (message.hwnd == m_nameField && message.wParam == VK_RETURN)
        {
            HandleCommand(RenameMesh);
            return true;
        }
        if (message.hwnd == m_nameField && message.wParam == VK_ESCAPE)
        {
            SetWindowTextW(m_nameField, SelectedMesh().name.c_str());
            SetFocus(m_sceneList);
            return true;
        }
    }
    if (m_draggedPlayerScript && message.message == WM_KEYDOWN && message.wParam == VK_ESCAPE)
    {
        ReleaseCapture();
        return true;
    }
    if (message.hwnd == m_assets && message.message == WM_KEYDOWN && message.wParam == VK_F2)
    {
        HandleCommand(RenameAssetFolderCommand);
        return true;
    }
    if (message.message == WM_KEYDOWN && message.wParam == VK_RETURN)
    {
        const auto focused = std::ranges::find(m_inspectorNumbers, message.hwnd);
        if (focused != m_inspectorNumbers.end())
        {
            ApplyInspectorNumber(static_cast<std::size_t>(focused - m_inspectorNumbers.begin()));
            return true;
        }
    }
    if (m_cameraPanOrigin && message.message == WM_KEYDOWN && message.wParam == VK_ESCAPE)
    {
        m_camera.position = *m_cameraPanOrigin;
        ReleaseCapture();
        UpdateProjectControls();
        return true;
    }
    if (message.message == WM_MOUSEWHEEL && ZoomViewportAt(
        {GET_X_LPARAM(message.lParam), GET_Y_LPARAM(message.lParam)}, GET_WHEEL_DELTA_WPARAM(message.wParam)))
        return true;
    if (m_keyCapture >= 0 && (message.message == WM_KEYDOWN || message.message == WM_SYSKEYDOWN))
    {
        const int key = static_cast<int>(message.wParam);
        if (key == VK_ESCAPE || IsPlayerKey(key))
        {
            if (key != VK_ESCAPE)
                m_playerControls.keys[m_keyCapture] = key;
            SetKeyCapture(-1);
            RefreshPlayerFields();
            UpdateProjectControls();
            if (IsPlaying())
                SetFocus(m_viewport);
        }
        return true;
    }
    if (HasPlayerFieldFocus() && message.message == WM_KEYDOWN && message.wParam == VK_RETURN)
    {
        ApplyPlayerFields();
        if (IsPlaying())
            SetFocus(m_viewport);
        return true;
    }
    if (m_dragEdit && message.message == WM_KEYDOWN && message.wParam == VK_ESCAPE)
    {
        SelectedMesh().position = m_dragPosition;
        // Capture loss normally commits the gesture. Clear the snapshot before releasing it.
        m_dragEdit.reset();
        ReleaseCapture();
        ShowInspectorSelection();
        return true;
    }
    return TranslateAcceleratorW(m_window, m_shortcuts, &message) != 0;
}

bool Application::IsEditorMinimized() const
{
    return IsIconic(m_window) != FALSE;
}

float Application::ElapsedSeconds() const
{
    const auto elapsed = m_playedTime +
        (m_playback == Playback::Playing ? Clock::now() - m_playStarted : Clock::duration::zero());
    return std::chrono::duration<float>(elapsed).count();
}

bool Application::IsPlaying() const
{
    return m_playback == Playback::Playing;
}

void Application::RestartPreview()
{
    m_playedTime = Clock::duration::zero();
    m_playStarted = Clock::now();
}

void Application::ShowGoalResult(bool reached)
{
    if (m_goalResultShown == reached)
        return;
    m_goalResultShown = reached;
    if (reached)
        LogInfo("Goal reached! Press R to restart.");
}

bool Application::IsPreviewActive() const
{
    return m_playback != Playback::Stopped;
}

bool Application::Render(const ClearColor& color, const std::array<float, 2>& gameplayOffset, const Camera2D* camera)
{
    if (m_titleDirty != HasUnsavedChanges())
        UpdateProjectTitle();
    RefreshConsole();
    RECT bounds{};
    if (!GetClientRect(m_viewport, &bounds) || !m_renderer->Resize(bounds.right, bounds.bottom))
        return false;
    auto frame = BuildSceneFrame(color, m_backgroundTint, m_primaryMesh, m_extraMeshes);
    // Keep the edit canvas steady while gameplay scripts animate the project background.
    if (!IsPreviewActive() && !m_showGameBackground)
        frame.background = EditorViewportColor;
    for (size_t axis = 0; axis < gameplayOffset.size(); ++axis)
        frame.meshes[m_playerMesh].meshPosition[axis] += gameplayOffset[axis];
    const auto& activeCamera = camera ? *camera : ProjectCamera();
    ApplyCamera(frame, activeCamera);
    if (!IsPreviewActive() && m_sceneSelection != 0)
    {
        const auto scene = FitSceneViewport(bounds.right, bounds.bottom);
        if (scene.right > scene.left && scene.bottom > scene.top)
        {
            const auto& selected = frame.meshes[m_sceneSelection - 1];
            const auto position = selected.meshPosition;
            // Bound the transformed mesh, then add a small screen-space margin.
            const auto box = GetMeshBounds(selected);
            const float left = box.low[0] - 8.0f / (scene.right - scene.left);
            const float right = box.high[0] + 8.0f / (scene.right - scene.left);
            const float bottom = box.low[1] - 8.0f / (scene.bottom - scene.top);
            const float top = box.high[1] + 8.0f / (scene.bottom - scene.top);
            constexpr std::array outlineColor{0.66f, 0.91f, 0.98f};
            for (const float y : {bottom, top})
                frame.meshes.push_back({{(left + right) / 2.0f, y}, (right - left) / 2.0f,
                    0.0f, MeshShape::EditorOutline, outlineColor});
            for (const float x : {left, right})
                frame.meshes.push_back({{x, (bottom + top) / 2.0f}, (top - bottom) / 2.0f,
                    std::numbers::pi_v<float> / 2.0f, MeshShape::EditorOutline, outlineColor});
            const float cornerWidth = 4.0f / (scene.right - scene.left);
            const float cornerHeight = 4.0f / (scene.bottom - scene.top);
            for (const float x : {left, right})
                for (const float y : {bottom, top})
                    frame.meshes.push_back({{x, y}, cornerWidth, 0.0f,
                        MeshShape::ArtRectangle, {0.88f, 0.98f, 1.0f}, cornerHeight / cornerWidth});
            // Both handles keep the same screen length when zooming or resizing.
            frame.meshes.push_back({position, 2.0f * MoveHandleLength / (scene.right - scene.left),
                0.0f, MeshShape::EditorArrow, {1.0f, 0.50f, 0.25f}});
            frame.meshes.push_back({position, 2.0f * MoveHandleLength / (scene.bottom - scene.top),
                std::numbers::pi_v<float> / 2.0f, MeshShape::EditorArrow, {0.57f, 0.88f, 0.39f}});
        }
    }
    const size_t backgroundCount = m_savedSettings.amberGrove
        ? DrawAmberGrove(frame, activeCamera, m_extraMeshes.size() + 1, m_playerMesh, m_obstacles, m_goalMesh,
            m_checkpointMesh, m_projectPath.empty() ? std::filesystem::path{} : m_projectPath.parent_path() / L"Assets")
        : 0;
    if (m_showViewportGrid && !IsPreviewActive())
    {
        // Add editor-only draw commands after world transforms so they never enter scene collision.
        std::vector<MeshDraw> grid;
        for (std::size_t axis = 0; axis < 2; ++axis)
        {
            constexpr float spacing = ViewportGridStep / 100.0f;
            const float center = activeCamera.Center(axis);
            const float zoom = activeCamera.Zoom();
            const int first = static_cast<int>(std::ceil((center - 1.0f / zoom) / spacing));
            const int last = static_cast<int>(std::floor((center + 1.0f / zoom) / spacing));
            for (int index = first; index <= last; ++index)
            {
                MeshDraw line;
                line.shape = MeshShape::EditorLine;
                line.meshPosition[axis] = (index * spacing - center) * zoom;
                line.meshRotation = axis == 0 ? std::numbers::pi_v<float> / 2.0f : 0.0f;
                for (std::size_t channel = 0; channel < line.tint.size(); ++channel)
                    line.tint[channel] = std::lerp(frame.background[channel], 1.0f, index == 0 ? 0.20f : 0.09f);
                grid.push_back(line);
            }
        }
        frame.meshes.insert(frame.meshes.begin() + backgroundCount, grid.begin(), grid.end());
    }
    return m_renderer->Render(frame);
}

std::array<float, 2> Application::ResolveMovement(const std::array<float, 2>& current,
    const std::array<float, 2>& desired) const
{
    if (current == desired)
        return desired;
    const auto frame = BuildSceneFrame({}, m_backgroundTint, m_primaryMesh, m_extraMeshes);
    return ResolveSceneMovement(frame, m_playerMesh, m_obstacles, current, desired);
}

bool Application::HasReachedGoal(const std::array<float, 2>& offset) const
{
    if (m_goalMesh < 0)
        return false;
    return ReachedSceneGoal(BuildSceneFrame({}, m_backgroundTint, m_primaryMesh, m_extraMeshes),
        m_playerMesh, m_goalMesh, offset);
}

std::optional<std::array<float, 2>> Application::CheckpointAt(const std::array<float, 2>& offset) const
{
    if (m_checkpointMesh < 0)
        return std::nullopt;
    return TouchCheckpoint(BuildSceneFrame({}, m_backgroundTint, m_primaryMesh, m_extraMeshes),
        m_playerMesh, m_checkpointMesh, offset);
}

bool Application::IsAtWorldFloor(float verticalOffset) const
{
    const auto frame = BuildSceneFrame({}, m_backgroundTint, m_primaryMesh, m_extraMeshes);
    return GetMeshBounds(frame.meshes[m_playerMesh]).low[1] + verticalOffset <= -0.999f;
}
bool Application::TestPreviewControls()
{
    m_skipPreviewBuild = true;
    const auto verifySceneControls = [&]
    {
        RECT client{}, play{}, stop{};
        GetClientRect(m_window, &client);
        GetWindowRect(m_play, &play);
        GetWindowRect(m_stop, &stop);
        POINT center{(play.left + stop.right) / 2, play.top};
        ScreenToClient(m_window, &center);
        if (std::abs(center.x - client.right / 2) > 1 || center.y >= ToolbarHeight || GetMenu(m_window))
            return false;
        for (UINT index = 0; index < MenuLabels.size(); ++index)
        {
            wchar_t label[16]{};
            GetDlgItemTextW(m_window, FirstToolbarMenuId + index, label, static_cast<int>(std::size(label)));
            if (std::wstring_view(label) != MenuLabels[index] || !GetSubMenu(m_menuRoot, index))
                return false;
        }

        const auto select = [&](LRESULT item)
        {
            const auto rows = SendMessageW(m_sceneList, LB_GETCOUNT, 0, 0);
            for (LRESULT row = 0; row < rows; ++row)
            {
                if (SendMessageW(m_sceneList, LB_GETITEMDATA, row, 0) != item)
                    continue;
                SendMessageW(m_sceneList, LB_SETCURSEL, row, 0);
                SendMessageW(m_window, WM_COMMAND, MAKEWPARAM(SceneList, LBN_SELCHANGE),
                    reinterpret_cast<LPARAM>(m_sceneList));
                return true;
            }
            return false;
        };
        if (!select(CameraRow) || !m_cameraSelected)
            return false;
        const auto oldZoom = m_camera.zoomPercent;
        const int testZoom = oldZoom == 125 ? 150 : 125;
        SetWindowTextW(m_inspectorNumbers[2], std::to_wstring(testZoom).c_str());
        ApplyInspectorNumber(2);
        if (m_camera.zoomPercent != testZoom)
            return false;
        RestoreSceneEdit(false);
        if (m_camera.zoomPercent != oldZoom || !select(0))
            return false;
        if (!m_savedSettings.amberGrove)
            return true;

        const auto meshSelection = m_checkpointMesh + 1;
        if (m_checkpointMesh < 0 || !select(meshSelection))
            return false;
        const int oldHeight = SelectedMesh().heightPercent;
        const int testHeight = oldHeight == 60 ? 90 : 60;
        SetWindowTextW(m_inspectorNumbers[HeightField], std::to_wstring(testHeight).c_str());
        ApplyInspectorNumber(HeightField);
        if (SelectedMesh().heightPercent != testHeight)
            return false;
        RestoreSceneEdit(false);
        return m_sceneSelection == static_cast<size_t>(meshSelection) &&
            SelectedMesh().heightPercent == oldHeight && select(0);
    };
    if (!verifySceneControls())
    {
        LogError("Editor scene or toolbar controls failed their smoke test.");
        return false;
    }
    LogWarning("Editor warning smoke test.");
    LogError("Editor console smoke test.");
    RefreshConsole();
    const auto count = SendMessageW(m_console, LB_GETCOUNT, 0, 0);
    if (count < 3 ||
        SendMessageW(m_console, LB_GETITEMDATA, count - 2, 0) != static_cast<LRESULT>(LogLevel::Warning) ||
        SendMessageW(m_console, LB_GETITEMDATA, count - 1, 0) != static_cast<LRESULT>(LogLevel::Error))
        return false;

    const auto send = [&](Command command) { SendMessageW(m_window, WM_COMMAND, command, 0); };
    send(ToggleConsoleErrors);
    const auto errors = SendMessageW(m_console, LB_GETCOUNT, 0, 0);
    if (errors == 0 || errors >= count)
        return false;
    for (LRESULT index = 0; index < errors; ++index)
        if (SendMessageW(m_console, LB_GETITEMDATA, index, 0) != static_cast<LRESULT>(LogLevel::Error))
            return false;
    send(ToggleConsoleWarnings);
    const auto warnings = SendMessageW(m_console, LB_GETCOUNT, 0, 0);
    if (warnings == 0 || warnings >= count)
        return false;
    // A filter changes the visible rows, but both buttons still count the full history.
    wchar_t errorsLabel[32]{}, warningsLabel[32]{};
    GetDlgItemTextW(m_window, ToggleConsoleErrors, errorsLabel, static_cast<int>(std::size(errorsLabel)));
    GetDlgItemTextW(m_window, ToggleConsoleWarnings, warningsLabel, static_cast<int>(std::size(warningsLabel)));
    if (std::format(L"Errors: {}", errors) != errorsLabel || std::format(L"Warnings: {}", warnings) != warningsLabel)
        return false;
    for (LRESULT index = 0; index < warnings; ++index)
        if (SendMessageW(m_console, LB_GETITEMDATA, index, 0) != static_cast<LRESULT>(LogLevel::Warning))
            return false;
    send(ToggleConsoleWarnings);
    if (SendMessageW(m_console, LB_GETCOUNT, 0, 0) != count)
        return false;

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

    constexpr ClearColor testColor{0.25f, 0.5f, 0.75f, 1.0f};
    m_sceneSelection = 0;
    SyncSceneListSelection();
    ShowInspectorSelection();
    send(ResetInspector);
    SendMessageW(m_inspectorSliders[0], TBM_SETPOS, TRUE, 50);
    SendMessageW(m_window, WM_HSCROLL, TB_THUMBPOSITION, reinterpret_cast<LPARAM>(m_inspectorSliders[0]));
    if (ApplyBackgroundTint(testColor, m_backgroundTint) != ClearColor{0.125f, 0.5f, 0.75f, 1.0f})
        return false;
    send(ResetInspector);
    if (ApplyBackgroundTint(testColor, m_backgroundTint) != testColor)
        return false;

    // Drive the same menu command used by the editor and render after switching.
    const auto otherApi = m_api == GraphicsApi::Direct3D11 ? GraphicsApi::Direct3D12 : GraphicsApi::Direct3D11;
    send(otherApi == GraphicsApi::Direct3D11 ? SelectDx11 : SelectDx12);
    return m_api == otherApi && Render({0.08f, 0.12f, 0.20f, 1.0f});
}

void Application::OpenToolbarMenu(UINT index)
{
    const HWND button = GetDlgItem(m_window, FirstToolbarMenuId + index);
    RECT anchor{};
    GetWindowRect(button, &anchor);
    const UINT choice = TrackPopupMenu(GetSubMenu(m_menuRoot, index), TPM_RETURNCMD | TPM_NONOTIFY,
        anchor.left, anchor.bottom, 0, m_window, nullptr);
    if (choice)
        HandleCommand(choice);
}

void Application::HandleCommand(UINT command)
{
    if (command >= FirstToolbarMenuId && command < FirstToolbarMenuId + MenuLabels.size())
    {
        OpenToolbarMenu(command - FirstToolbarMenuId);
        return;
    }
    if (m_previewBuild && (command == Play || command == Open || command == NewProject ||
        command == SaveProjectAs || command == RunProject || command == ExportProject))
        return;
    switch (command)
    {
    case OpenAssetScript:
        OpenAsset(ListView_GetNextItem(m_assets, -1, LVNI_SELECTED));
        return;
    case ApplyComponent:
        ApplyComponentValue();
        return;
    case OpenComponentMenu:
    {
        if (m_sceneSelection == 0 || m_playback != Playback::Stopped || m_previewBuild)
            return;
        const bool goal = m_goalMesh >= 0 && m_sceneSelection == static_cast<size_t>(m_goalMesh) + 1;
        const bool player = m_sceneSelection == m_playerMesh + 1;
        const bool platform = IsPlatformer() && !goal && !player &&
            (m_obstacles & (std::uint32_t{1} << (m_sceneSelection - 1)));
        auto& scripts = m_componentScripts[m_sceneSelection - 1];
        const HMENU menu = CreatePopupMenu();
        if (!menu)
            return;
        if (platform)
            AppendMenuW(menu, MF_STRING, 3, static_cast<int>(m_sceneSelection - 1) == m_checkpointMesh ?
                L"Remove Checkpoint" : L"Set Checkpoint");
        else if (IsPlatformer() && (player || goal))
        {
            AppendMenuW(menu, MF_STRING, 1, goal ? L"Goal.cpp" : L"Player.cpp");
#ifdef HIRO_ENABLE_CSHARP
            AppendMenuW(menu, MF_STRING, 2, goal ? L"Goal.cs" : L"Player.cs");
#endif
        }
        const int asset = ListView_GetNextItem(m_assets, -1, LVNI_SELECTED);
        const auto selectedScript = BindableAssetScript(asset);
        const bool canAttach = selectedScript && CanAttachComponent(m_sceneSelection, selectedScript->file);
        const std::wstring attachLabel = canAttach ?
            L"Attach " + std::wstring(selectedScript->file.begin(), selectedScript->file.end()) :
            L"Attach selected script from Assets";
        AppendMenuW(menu, MF_STRING | (canAttach ? MF_ENABLED : MF_GRAYED), 4, attachLabel.c_str());
        for (size_t index = 0; index < scripts.size(); ++index)
        {
            const auto& file = scripts[index].file;
            const auto label = L"Remove " + std::wstring(file.begin(), file.end());
            AppendMenuW(menu, MF_STRING, 100 + index, label.c_str());
        }
        RECT bounds{};
        GetWindowRect(m_addComponent, &bounds);
        const UINT choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY,
            bounds.left, bounds.bottom, 0, m_window, nullptr);
        DestroyMenu(menu);
        if (choice == 3)
        {
            const auto previous = CurrentSceneEdit();
            const int selected = static_cast<int>(m_sceneSelection - 1);
            m_checkpointMesh = m_checkpointMesh == selected ? -1 : selected;
            RefreshSceneList();
            RecordSceneEdit(previous);
        }
        else if (choice == 4 && canAttach)
            AssignAssetScript(*selectedScript, m_sceneSelection);
        else if (choice >= 100)
        {
            const auto previous = CurrentSceneEdit();
            scripts.erase(scripts.begin() + (choice - 100));
            ShowInspectorSelection();
            RecordSceneEdit(previous);
        }
        else if (choice)
            AssignAssetScript({goal, choice == 2});
        return;
    }
    case AssignSelectedAssetScript:
        if (const auto script = BindableAssetScript(ListView_GetNextItem(m_assets, -1, LVNI_SELECTED)))
            AssignAssetScript(*script, m_sceneSelection);
        return;
    case OpenSceneAddMenu:
    {
        RECT anchor{};
        GetWindowRect(m_sceneAdd, &anchor);
        ShowSceneAddMenu({anchor.left, anchor.bottom});
        return;
    }
    case RefreshAssetList:
        RefreshAssets();
        return;
    case ToggleAssetsList:
    {
        const int selected = ListView_GetNextItem(m_assets, -1, LVNI_SELECTED);
        if (ListView_SetView(m_assets, m_assetsListView ? LV_VIEW_ICON : LV_VIEW_DETAILS) < 0)
            return;
        m_assetsListView = !m_assetsListView;
        if (m_assetsListView)
            ListView_SetColumnWidth(m_assets, 0, LVSCW_AUTOSIZE_USEHEADER);
        if (selected >= 0)
            ListView_EnsureVisible(m_assets, selected, FALSE);
        CheckMenuItem(m_windowMenu, ToggleAssetsList, MF_BYCOMMAND |
            (m_assetsListView ? MF_CHECKED : MF_UNCHECKED));
        return;
    }
    case AssetUp:
        OpenAssetFolder(m_assetFolder.parent_path());
        return;
    case NewScriptMenu:
    {
        RECT button{};
        GetWindowRect(GetDlgItem(m_window, NewScriptMenu), &button);
        ShowAssetMenu({button.left, button.bottom});
        return;
    }
    case ImportAssetFile:
        ImportAsset();
        return;
    case NewCSharpScript:
    case NewCppScript:
        CreateAssetFile(command == NewCSharpScript ? AssetKind::CSharp : AssetKind::Cpp);
        return;
    case NewAssetFolder:
        CreateAssetFolder();
        return;
    case RenameAssetFolderCommand:
    {
        const int index = ListView_GetNextItem(m_assets, -1, LVNI_SELECTED);
        if (IsAssetFolder(index))
            ListView_EditLabel(m_assets, index);
        return;
    }
    case Play:
        if (m_playback != Playback::Playing)
        {
            if (m_cameraPanOrigin)
                ReleaseCapture();
            ReadPlayerFields();
            if (m_playback == Playback::Stopped && !PrepareEditorPlay())
                return;
            if (m_playback == Playback::Stopped)
                LogInfo(IsPlatformer() ? "Play started. Movement and jump use the Player Inspector bindings." :
                    "Play started. Use the arrow keys to move the player mesh.");
            m_playStarted = Clock::now();
            m_playback = Playback::Playing;
            SetFocus(m_viewport);
        }
        break;
    case Pause:
        GameplayKeyboard.Clear();
        if (m_playback == Playback::Playing)
        {
            m_playedTime += Clock::now() - m_playStarted;
            m_playback = Playback::Paused;
        }
        break;
    case Stop:
        GameplayKeyboard.Clear();
        SetKeyCapture(-1);
        m_playedTime = Clock::duration::zero();
        m_playback = Playback::Stopped;
        break;
    case RemoveScript:
    {
        if (m_playback != Playback::Stopped || !IsPlatformer())
            return;
        const auto previous = CurrentSceneEdit();
        if (m_sceneSelection == m_playerMesh + 1)
            m_playerScriptRemoved = true;
        else if (m_goalMesh >= 0 && m_sceneSelection == static_cast<size_t>(m_goalMesh) + 1)
            m_goalScript = GoalScript::None;
        ShowInspectorSelection();
        UpdateProjectControls();
        RecordSceneEdit(previous);
        return;
    }
    case CaptureLeftKey:
    case CaptureRightKey:
    case CaptureJumpKey:
        ReadPlayerFields();
        SetKeyCapture(static_cast<int>(command - CaptureLeftKey));
        return;
    case SelectDx11:
    case SelectDx12:
    case SelectOpenGL:
    case SelectVulkan:
        if (!SelectGraphicsApi(command == SelectVulkan ? GraphicsApi::Vulkan : command == SelectOpenGL ? GraphicsApi::OpenGL :
                command == SelectDx11 ? GraphicsApi::Direct3D11 : GraphicsApi::Direct3D12))
            LogError("Could not change the editor graphics API.");
        return;
    case Exit:
        if (ConfirmProjectChange())
            PostQuitMessage(0);
        return;
    case Open:
        ChooseProject(ProjectDialog::Open);
        return;
    case NewProject:
        ChooseProject(ProjectDialog::New);
        return;
    case SaveProjectAs:
        ChooseProject(ProjectDialog::SaveAs);
        return;
    case RunProject:
        RunSavedProject();
        return;
    case ExportProject:
        ExportSavedProject();
        return;
    case FocusScene:
        SetFocus(m_sceneList);
        return;
    case FocusAssets:
        SetFocus(m_assets);
        return;
    case FocusConsole:
        SetFocus(m_console);
        return;
    case ToggleViewportGrid:
        m_showViewportGrid = !m_showViewportGrid;
        SetWindowTextW(m_viewportToolbar[1], m_showViewportGrid ? L"Grid: On" : L"Grid: Off");
        CheckMenuItem(m_windowMenu, ToggleViewportGrid, MF_BYCOMMAND |
            (m_showViewportGrid ? MF_CHECKED : MF_UNCHECKED));
        return;
    case ToggleViewportSnap:
        m_snapToViewportGrid = !m_snapToViewportGrid;
        SetWindowTextW(m_viewportToolbar[2], m_snapToViewportGrid ? L"Snap: On" : L"Snap: Off");
        CheckMenuItem(m_windowMenu, ToggleViewportSnap, MF_BYCOMMAND |
            (m_snapToViewportGrid ? MF_CHECKED : MF_UNCHECKED));
        return;
    case ResetViewportCamera:
        if (!IsPreviewActive())
        {
            if (m_cameraPanOrigin)
                ReleaseCapture();
            m_camera = {};
            UpdateProjectControls();
        }
        return;
    case ToggleGameBackground:
        m_showGameBackground = !m_showGameBackground;
        SetWindowTextW(m_viewportToolbar[4], m_showGameBackground ? L"BG: Game" : L"BG: Edit");
        CheckMenuItem(m_windowMenu, ToggleGameBackground,
            MF_BYCOMMAND | (m_showGameBackground ? MF_CHECKED : MF_UNCHECKED));
        return;
    case ResetEditorLayout:
        if (m_activeDivider != PanelDivider::None)
            ReleaseCapture();
        ResetPanelLayout();
        LayoutEditor();
        SavePanelLayout();
        return;
    case FrameSelected:
        if (!IsPreviewActive() && m_sceneSelection != 0 && !m_dragEdit && !m_cameraPanOrigin)
        {
            const auto frame = BuildSceneFrame({}, m_backgroundTint, SelectedMesh(), {});
            const auto bounds = GetMeshBounds(frame.meshes.front());
            for (std::size_t axis = 0; axis < m_camera.position.size(); ++axis)
                m_camera.position[axis] = std::clamp(
                    static_cast<int>(std::lround(50.0f * (bounds.low[axis] + bounds.high[axis]))),
                    -Camera2D::CenterLimit, Camera2D::CenterLimit);
            const float extent = (std::max)(bounds.high[0] - bounds.low[0], bounds.high[1] - bounds.low[1]);
            // Target 65% of the viewport to leave room around the selected mesh.
            m_camera.zoomPercent = std::clamp(static_cast<int>(std::lround(130.0f / extent)),
                Camera2D::MinZoom, Camera2D::MaxZoom);
            UpdateProjectControls();
        }
        return;
    case ClearConsole:
        ClearLogHistory();
        RefreshConsole();
        return;
    case ToggleConsoleErrors:
    case ToggleConsoleWarnings:
    {
        const auto level = command == ToggleConsoleErrors ? LogLevel::Error : LogLevel::Warning;
        if (m_consoleFilter == level)
            m_consoleFilter.reset();
        else
            m_consoleFilter = level;
        RefreshConsole(true);
        return;
    }
    case CopyConsoleText:
        CopyConsole();
        return;
    case SpeedHalf:
    case SpeedNormal:
    case SpeedFast:
        m_playerSpeedPercent = 50 * static_cast<int>(command - SpeedHalf + 1);
        if (IsWindowVisible(m_playerScript))
            RefreshPlayerFields();
        UpdateProjectControls();
        LogInfo(std::format("Player speed set to {}%.", m_playerSpeedPercent).c_str());
        return;
    case OpenViewportZoom:
    {
        RECT anchor{};
        GetWindowRect(m_viewportToolbar.back(), &anchor);
        const auto choice = TrackPopupMenu(m_zoomMenu, TPM_RETURNCMD | TPM_NONOTIFY,
            anchor.left, anchor.bottom, 0, m_window, nullptr);
        if (choice != 0)
            HandleCommand(choice);
        return;
    }
    case Zoom50:
    case Zoom100:
    case Zoom150:
    case Zoom200:
        if (m_dragEdit)
            ReleaseCapture();
        m_camera.zoomPercent = 50 * static_cast<int>(command - Zoom50 + 1);
        UpdateProjectControls();
        LogInfo(std::format("Camera zoom set to {}%.", m_camera.zoomPercent).c_str());
        return;
    case Save:
        if (!m_projectPath.empty())
            SaveCurrentProject();
        return;
    case ResetInspector:
    {
        const auto previous = CurrentSceneEdit();
        if (m_cameraSelected)
            m_camera = {};
        else if (m_sceneSelection != 0)
        {
        {
            auto& mesh = SelectedMesh();
            mesh.position = {};
            mesh.scale = DefaultMeshScale;
            mesh.rotation = 0;
            mesh.heightPercent = 100;
        }
        }
        else
            m_backgroundTint.fill(DefaultTintPercent);
        ShowInspectorSelection();
        RecordSceneEdit(previous);
        return;
    }
    case UndoScene:
    case RedoScene:
        if (m_playback != Playback::Stopped)
            return;
        if (m_dragEdit)
            ReleaseCapture();
        RestoreSceneEdit(command == RedoScene);
        return;
    case OpenTintMenu:
    {
        if (m_sceneSelection == 0)
            return;
        const HMENU menu = CreatePopupMenu();
        if (!menu)
            return;
        for (UINT index = 0; index < std::size(TintPresets); ++index)
        {
            const auto& preset = TintPresets[index];
            AppendMenuW(menu, MF_STRING | (preset.color == SelectedMesh().tint ? MF_CHECKED : MF_UNCHECKED),
                TintOriginal + index, preset.name);
        }
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, TintCustom, L"Custom Color...");
        RECT anchor{};
        GetWindowRect(m_inspectorTint, &anchor);
        const UINT choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY,
            anchor.left, anchor.bottom, 0, m_window, nullptr);
        DestroyMenu(menu);
        if (choice != 0)
            HandleCommand(choice);
        return;
    }
    case TintOriginal:
    case TintAmber:
    case TintMint:
    case TintViolet:
    {
        if (m_sceneSelection == 0)
            return;
        SetSelectedTint(TintPresets[command - TintOriginal].color);
        return;
    }
    case TintCustom:
    {
        if (m_sceneSelection == 0)
            return;
        CHOOSECOLORW dialog{};
        dialog.lStructSize = sizeof(dialog);
        dialog.hwndOwner = m_window;
        dialog.rgbResult = SelectedMesh().tint;
        dialog.lpCustColors = m_customColors.data();
        dialog.Flags = CC_RGBINIT | CC_FULLOPEN;
        if (ChooseColorW(&dialog))
            SetSelectedTint(dialog.rgbResult);
        else if (const auto error = CommDlgExtendedError(); error != 0)
            LogError(std::format("Could not open the color picker (0x{:08X}).", error).c_str());
        return;
    }
    case RenameMesh:
    {
        if (m_sceneSelection == 0 || m_playback != Playback::Stopped)
            return;
        wchar_t buffer[MaxMeshNameLength + 1]{};
        GetWindowTextW(m_nameField, buffer, static_cast<int>(std::size(buffer)));
        const std::wstring name(buffer);
        if (!IsValidMeshName(name))
        {
            LogError("Invalid mesh name.");
            return;
        }
        const auto previous = CurrentSceneEdit();
        SelectedMesh().name = name;
        RefreshSceneList();
        RecordSceneEdit(previous);
        return;
    }
    case SetPlayerMesh:
    {
        if (m_sceneSelection == 0 || m_playback != Playback::Stopped)
            return;
        const auto previous = CurrentSceneEdit();
        m_playerMesh = m_sceneSelection - 1;
        if (m_checkpointMesh == static_cast<int>(m_playerMesh))
            m_checkpointMesh = -1;
        if (m_goalMesh == static_cast<int>(m_playerMesh))
            m_goalMesh = -1;
        RefreshSceneList();
        ShowInspectorSelection();
        RecordSceneEdit(previous);
        return;
    }
    case ToggleObstacle:
    {
        if (m_sceneSelection == 0)
            return;
        const auto previous = CurrentSceneEdit();
        m_obstacles ^= std::uint32_t{1} << (m_sceneSelection - 1);
        if (m_checkpointMesh == static_cast<int>(m_sceneSelection - 1))
            m_checkpointMesh = -1;
        if (m_goalMesh == static_cast<int>(m_sceneSelection - 1))
            m_goalMesh = -1;
        RefreshSceneList();
        ShowInspectorSelection();
        RecordSceneEdit(previous);
        return;
    }
    case ToggleGoal:
    {
        if (m_sceneSelection == 0 || m_sceneSelection == m_playerMesh + 1 || m_playback != Playback::Stopped)
            return;
        const auto previous = CurrentSceneEdit();
        const auto target = static_cast<int>(m_sceneSelection - 1);
        m_goalMesh = m_goalMesh == target ? -1 : target;
        m_obstacles &= ~(std::uint32_t{1} << target);
        if (m_checkpointMesh == target)
            m_checkpointMesh = -1;
        RefreshSceneList();
        ShowInspectorSelection();
        RecordSceneEdit(previous);
        return;
    }
    case AddTriangle:
    case AddQuad:
    case DuplicateMesh:
    case RemoveTriangle:
    {
        if (m_dragEdit)
            ReleaseCapture();
        const auto previous = CurrentSceneEdit();
        if (command == DuplicateMesh && m_sceneSelection != 0 && m_extraMeshes.size() < MaxSceneMeshes - 1)
        {
            auto copy = SelectedMesh();
            // Offset the duplicate inward when the original is near the right or top boundary.
            constexpr int separation = 20;
            for (auto& coordinate : copy.position)
                coordinate += coordinate <= MaxPositionPercent - separation ? separation : -separation;
            const auto source = std::uint32_t{1} << (m_sceneSelection - 1);
            m_componentScripts[m_extraMeshes.size() + 1] = m_componentScripts[m_sceneSelection - 1];
            m_extraMeshes.push_back(copy);
            if (m_obstacles & source)
                m_obstacles |= std::uint32_t{1} << m_extraMeshes.size();
            m_sceneSelection = m_extraMeshes.size() + 1;
        }
        else if ((command == AddTriangle || command == AddQuad) && m_extraMeshes.size() < MaxSceneMeshes - 1)
        {
            m_cameraSelected = false;
            m_sceneExpanded = true;
            m_extraMeshes.push_back({{40, 25}, 60, 0,
                command == AddQuad ? MeshShape::Quad : MeshShape::Triangle});
            m_sceneSelection = m_extraMeshes.size() + 1;
        }
        else if (command == RemoveTriangle && m_sceneSelection > 1)
        {
            const size_t removed = m_sceneSelection - 1;
            for (size_t index = removed; index < m_extraMeshes.size(); ++index)
                m_componentScripts[index] = std::move(m_componentScripts[index + 1]);
            m_componentScripts[m_extraMeshes.size()].clear();
            if (m_checkpointMesh == static_cast<int>(removed))
                m_checkpointMesh = -1;
            else if (m_checkpointMesh > static_cast<int>(removed))
                --m_checkpointMesh;
            const auto lowerBits = (std::uint32_t{1} << removed) - 1;
            m_obstacles = (m_obstacles & lowerBits) | ((m_obstacles >> 1) & ~lowerBits);
            if (m_playerMesh == removed)
                m_playerMesh = 0;
            else if (m_playerMesh > removed)
                --m_playerMesh;
            if (m_goalMesh == static_cast<int>(removed))
                m_goalMesh = -1;
            else if (m_goalMesh > static_cast<int>(removed))
                --m_goalMesh;
            if (m_goalMesh == static_cast<int>(m_playerMesh))
                m_goalMesh = -1;
            m_extraMeshes.erase(m_extraMeshes.begin() + (m_sceneSelection - 2));
            --m_sceneSelection;
        }
        RefreshSceneList();
        ShowInspectorSelection();
        RecordSceneEdit(previous);
        return;
    }
    default:
        return;
    }
    UpdateTransport();
}

void Application::UpdateTransport() const
{
    const bool componentsEditable = m_playback == Playback::Stopped && !m_previewBuild;
    for (const HWND control : {m_addComponent, m_componentValue, GetDlgItem(m_window, ApplyComponent)})
        EnableWindow(control, componentsEditable);
    UpdateEditMenu();
    EnableWindow(m_nameField, m_playback == Playback::Stopped);
    EnableWindow(m_renameButton, m_playback == Playback::Stopped);
    for (const HWND number : m_inspectorNumbers)
        if (number)
            EnableWindow(number, m_playback == Playback::Stopped);
    if (m_inspectorPlayer)
        EnableWindow(m_inspectorPlayer, m_sceneSelection != m_playerMesh + 1 && m_playback == Playback::Stopped);
    if (m_inspectorGoal)
        EnableWindow(m_inspectorGoal, m_sceneSelection != 0 && m_sceneSelection != m_playerMesh + 1 &&
            m_playback == Playback::Stopped);
    if (m_removeScript)
    {
        const bool playerSelected = m_sceneSelection == m_playerMesh + 1;
        EnableWindow(m_removeScript, m_playback == Playback::Stopped &&
            (playerSelected ? !m_playerScriptRemoved : m_goalScript != GoalScript::None));
    }
    EnableWindow(m_play, !m_previewBuild && m_playback != Playback::Playing);
    EnableWindow(m_pause, m_playback == Playback::Playing);
    EnableWindow(m_stop, m_playback != Playback::Stopped);
}

LRESULT CALLBACK Application::WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    const auto app = reinterpret_cast<Application*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (app && message == WM_TIMER && wParam == PreviewBuildTimer)
    {
        app->PollPreviewBuild();
        return 0;
    }
    if (app && app->HandlePlayerScriptDrag(message, lParam))
        return 0;
    if (app && (message == WM_LBUTTONDOWN || message == WM_LBUTTONUP || message == WM_MOUSEMOVE ||
        message == WM_CAPTURECHANGED || (message == WM_SETCURSOR && LOWORD(lParam) == HTCLIENT &&
            reinterpret_cast<HWND>(wParam) == window)) &&
        app->HandlePanelResize(message, lParam))
        return message == WM_SETCURSOR ? TRUE : 0;

    if (message == WM_GETMINMAXINFO)
    {
        RECT minimum{0, 0, MinEditorWidth, MinEditorHeight};
        AdjustWindowRect(&minimum, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, FALSE);
        auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
        info->ptMinTrackSize.x = minimum.right - minimum.left;
        info->ptMinTrackSize.y = minimum.bottom - minimum.top;
        return 0;
    }
    if (message == WM_SIZE && wParam != SIZE_MINIMIZED)
    {
        if (app)
            app->LayoutEditor();
    }
    if (message == WM_ACTIVATE && LOWORD(wParam) == WA_INACTIVE)
    {
        GameplayKeyboard.Clear();
        if (app)
            app->SetKeyCapture(-1);
    }
    if (message == WM_ERASEBKGND)
    {
        const auto dc = reinterpret_cast<HDC>(wParam);
        RECT bounds{};
        GetClientRect(window, &bounds);
        SetDCBrushColor(dc, HighContrastEnabled() ? GetSysColor(COLOR_BTNFACE) : EditorBackground);
        const auto brush = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
        FillRect(dc, &bounds, brush);
        if (app && !app->m_layout.empty())
        {
            const int width = bounds.right;
            const int bottom = bounds.bottom - app->BottomPanelHeight(bounds.bottom);
            const int scene = (std::min)(app->m_sceneWidth, width - app->m_inspectorWidth - MinViewportWidth);
            const int inspector = width - app->m_inspectorWidth;
            const int assets = app->AssetsPanelWidth(width);
            const int assetFolders = app->AssetFoldersDivider(width);
            if (!HighContrastEnabled())
            {
                const RECT headers[]{
                    {0, ToolbarHeight, scene - DividerWidth, ToolbarHeight + 34},
                    {scene, ToolbarHeight, inspector, ToolbarHeight + ViewportToolbarHeight},
                    {inspector + DividerWidth, ToolbarHeight, width, ToolbarHeight + 34},
                    {0, bottom, width, bottom + 25}
                };
                SetDCBrushColor(dc, PanelHeader);
                for (const auto& header : headers)
                    FillRect(dc, &header, brush);
            }
            const RECT guides[]{
                {scene - 6, ToolbarHeight, scene - 3, bottom - DividerWidth},
                {inspector + 3, ToolbarHeight, inspector + 6, bottom - DividerWidth},
                {0, bottom - 6, bounds.right, bottom - 3},
                {assets - 1, bottom, assets + 2, bounds.bottom},
                {assetFolders - 1, bottom + AssetFoldersTop, assetFolders + 1, bounds.bottom - 7}
            };
            SetDCBrushColor(dc, HighContrastEnabled() ? GetSysColor(COLOR_BTNTEXT) : RGB(81, 78, 74));
            for (const auto& guide : guides)
                FillRect(dc, &guide, brush);
        }
        return TRUE;
    }
    if (message == WM_DRAWITEM)
    {
        const auto& item = *reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);
        if (item.CtlType == ODT_BUTTON)
        {
            const bool active = app && ((item.CtlID == ToggleConsoleErrors && app->m_consoleFilter == LogLevel::Error) ||
                (item.CtlID == ToggleConsoleWarnings && app->m_consoleFilter == LogLevel::Warning));
            DrawEditorButton(item, active);
            return TRUE;
        }
    }
    if (message == WM_MEASUREITEM && (wParam == SceneList || wParam == AssetFolders))
    {
        reinterpret_cast<MEASUREITEMSTRUCT*>(lParam)->itemHeight = wParam == SceneList ? 24 : 17;
        return TRUE;
    }
    if (message == WM_DRAWITEM && (wParam == SceneList || wParam == AssetFolders))
    {
        DrawEditorListRow(*reinterpret_cast<const DRAWITEMSTRUCT*>(lParam));
        return TRUE;
    }
    if (message == WM_DRAWITEM && wParam == ConsoleId)
    {
        DrawConsoleLine(*reinterpret_cast<const DRAWITEMSTRUCT*>(lParam));
        return TRUE;
    }
    if (message == WM_CTLCOLORLISTBOX && GetDlgCtrlID(reinterpret_cast<HWND>(lParam)) == ConsoleId)
    {
        SetDCBrushColor(reinterpret_cast<HDC>(wParam), ConsoleBackground);
        return reinterpret_cast<LRESULT>(GetStockObject(DC_BRUSH));
    }
    if ((message == WM_CTLCOLORSTATIC || message == WM_CTLCOLORLISTBOX || message == WM_CTLCOLOREDIT) &&
        !HighContrastEnabled())
    {
        const auto dc = reinterpret_cast<HDC>(wParam);
        const bool list = message != WM_CTLCOLORSTATIC;
        const bool logo = GetDlgCtrlID(reinterpret_cast<HWND>(lParam)) == LogoId;
        const int id = GetDlgCtrlID(reinterpret_cast<HWND>(lParam));
        const bool heading = id >= SceneHeadingId && id <= TransformHeadingId;
        const bool scriptHeader = id == PlayerScript;
        const auto background = list ? ConsoleBackground : heading || scriptHeader ? PanelHeader : EditorBackground;
        const bool build = app && GetDlgCtrlID(reinterpret_cast<HWND>(lParam)) == BuildStatusId;
        const auto buildColor = build && app->m_buildState == BuildState::Failed ? RGB(255, 120, 120) :
            build && (app->m_buildState == BuildState::Cached || app->m_buildState == BuildState::Succeeded) ?
            RGB(154, 214, 154) : EditorAccent;
        SetTextColor(dc, logo || build ? buildColor : heading ? EditorAccent : EditorText);
        SetBkColor(dc, background);
        SetDCBrushColor(dc, background);
        return reinterpret_cast<LRESULT>(GetStockObject(DC_BRUSH));
    }
    if (message == WM_NCCREATE)
    {
        const auto creation = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(creation->lpCreateParams));
    }
    if (app && message == WM_CONTEXTMENU && wParam)
    {
        const HWND source = reinterpret_cast<HWND>(wParam);
        POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        if (point.x == -1 && point.y == -1)
        {
            RECT assets{};
            GetWindowRect(source, &assets);
            point = {assets.left + 8, assets.top + 8};
        }
        if (source == app->m_assets || source == app->m_assetFolders)
        {
            app->ShowAssetMenu(point);
            return 0;
        }
        if (source == app->m_sceneList)
        {
            app->ShowSceneAddMenu(point);
            return 0;
        }
        const auto capture = std::ranges::find(app->m_keyCaptureButtons, source);
        if (capture != app->m_keyCaptureButtons.end())
        {
            app->SetKeyCapture(-1);
            const HMENU menu = CreatePopupMenu();
            if (menu)
            {
                for (const auto& [key, name] : PlayerKeyNames)
                    AppendMenuW(menu, MF_STRING, key + 1, name);
                for (int key = 'A'; key <= 'Z'; ++key)
                {
                    if (!IsPlayerKey(key))
                        continue;
                    const wchar_t name[]{static_cast<wchar_t>(key), L'\0'};
                    AppendMenuW(menu, MF_STRING, key + 1, name);
                }
                const auto command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON,
                    point.x, point.y, 0, window, nullptr);
                DestroyMenu(menu);
                if (command)
                {
                    app->m_playerControls.keys[capture - app->m_keyCaptureButtons.begin()] = command - 1;
                    app->RefreshPlayerFields();
                    app->UpdateProjectControls();
                    if (app->IsPlaying())
                        SetFocus(app->m_viewport);
                }
            }
            return 0;
        }
    }
    if (app && message == WM_NOTIFY)
    {
        const auto* notification = reinterpret_cast<const NMHDR*>(lParam);
        if (notification->hwndFrom == app->m_assets && notification->code == NM_CUSTOMDRAW &&
            ListView_GetView(app->m_assets) == LV_VIEW_ICON && !HighContrastEnabled())
        {
            const auto& draw = reinterpret_cast<const NMLVCUSTOMDRAW*>(lParam)->nmcd;
            if (draw.dwDrawStage == CDDS_PREPAINT)
                return CDRF_NOTIFYITEMDRAW;
            if (draw.dwDrawStage == CDDS_ITEMPREPAINT)
            {
                const int index = static_cast<int>(draw.dwItemSpec);
                RECT icon{};
                if (ListView_GetItemRect(app->m_assets, index, &icon, LVIR_ICON))
                {
                    const int center = (icon.left + icon.right) / 2;
                    const bool selected = (ListView_GetItemState(app->m_assets, index, LVIS_SELECTED) & LVIS_SELECTED) != 0;
                    const auto pen = SelectObject(draw.hdc, GetStockObject(DC_PEN));
                    const auto brush = SelectObject(draw.hdc, GetStockObject(DC_BRUSH));
                    SetDCPenColor(draw.hdc, selected ? EditorAccent : RGB(59, 60, 66));
                    SetDCBrushColor(draw.hdc, selected ? RGB(53, 42, 32) : RGB(33, 34, 38));
                    // Leave the native item in charge of labels, drag initiation and accessibility.
                    RoundRect(draw.hdc, center - 44, icon.top - 2, center + 44, icon.bottom + 29, 8, 8);
                    SelectObject(draw.hdc, brush);
                    SelectObject(draw.hdc, pen);
                }
            }
            return CDRF_DODEFAULT;
        }
        if (notification->hwndFrom == app->m_assets &&
            (notification->code == LVN_BEGINLABELEDITW || notification->code == LVN_ENDLABELEDITW))
        {
            const auto& item = reinterpret_cast<const NMLVDISPINFOW*>(lParam)->item;
            if (notification->code == LVN_BEGINLABELEDITW)
                return app->IsAssetFolder(item.iItem) ? FALSE : TRUE;
            return item.pszText && app->RenameAssetFolder(item.iItem, item.pszText);
        }
        if (notification->hwndFrom == app->m_assets && notification->code == NM_DBLCLK)
        {
            app->OpenAsset(reinterpret_cast<const NMITEMACTIVATE*>(lParam)->iItem);
            return 0;
        }
        if (notification->hwndFrom == app->m_assets && notification->code == LVN_BEGINDRAG)
        {
            const int index = reinterpret_cast<const NMLISTVIEW*>(lParam)->iItem;
            app->m_draggedPlayerScript = app->BindableAssetScript(index);
            if (app->m_draggedPlayerScript)
            {
                SetCapture(window);
                if (GetCapture() != window)
                    app->m_draggedPlayerScript.reset();
                app->ShowScriptDropHint(false);
            }
            return 0;
        }
    }
    if (message == WM_COMMAND || message == WM_HSCROLL)
    {
        if (app)
        {
            if (message == WM_COMMAND)
            {
                if (LOWORD(wParam) == AssetFolders)
                {
                    if (HIWORD(wParam) == LBN_DBLCLK)
                    {
                        const auto selected = SendMessageW(app->m_assetFolders, LB_GETCURSEL, 0, 0);
                        if (selected >= 0 && static_cast<size_t>(selected) < app->m_visibleFolders.size())
                            app->OpenAssetFolder(app->m_visibleFolders[selected]);
                    }
                }
                else if (LOWORD(wParam) == AssetSearch)
                {
                    if (HIWORD(wParam) == EN_CHANGE)
                        app->RefreshAssets();
                }
                else if (LOWORD(wParam) == SceneSearch)
                {
                    if (HIWORD(wParam) == EN_CHANGE)
                        app->RefreshSceneList();
                }
                else if (LOWORD(wParam) >= PlayerSpeedField && LOWORD(wParam) <= PlayerJumpKeyField)
                {
                    if (HIWORD(wParam) == EN_KILLFOCUS)
                        app->ApplyPlayerFields();
                    else if (HIWORD(wParam) == EN_SETFOCUS)
                        GameplayKeyboard.Clear();
                }
                else if ((LOWORD(wParam) >= InspectorNumberX && LOWORD(wParam) <= InspectorNumberRotation) ||
                    LOWORD(wParam) == InspectorNumberHeight)
                {
                    if (HIWORD(wParam) == EN_KILLFOCUS)
                        app->ApplyInspectorNumber(LOWORD(wParam) == InspectorNumberHeight ?
                            HeightField : LOWORD(wParam) - InspectorNumberX);
                }
                else if (LOWORD(wParam) == ComponentChoice)
                {
                    if (HIWORD(wParam) == CBN_SELCHANGE)
                        app->RefreshComponentValue();
                }
                else if (LOWORD(wParam) == SceneList)
                {
                    if (HIWORD(wParam) == LBN_DBLCLK)
                        app->ToggleSceneGroup();
                    if (HIWORD(wParam) == LBN_SELCHANGE)
                    {
                        const auto row = SendMessageW(app->m_sceneList, LB_GETCURSEL, 0, 0);
                        const auto selected = SendMessageW(app->m_sceneList, LB_GETITEMDATA, row, 0);
                        if (row >= 0 && (selected >= 0 || selected == CameraRow))
                        {
                            app->m_cameraSelected = selected == CameraRow;
                            app->m_sceneSelection = app->m_cameraSelected ? 0 : static_cast<size_t>(selected);
                            app->ShowInspectorSelection();
                        }
                    }
                }
                else
                    app->HandleCommand(LOWORD(wParam));
            }
            else if (lParam != 0)
            {
                const auto previous = app->CurrentSceneEdit();
                const auto action = LOWORD(wParam);
                if (action == TB_THUMBTRACK && !app->m_sliderEdit)
                    app->m_sliderEdit = previous;
                app->ReadInspectorValues();
                if (action != TB_THUMBTRACK)
                {
                    app->RecordSceneEdit(app->m_sliderEdit.value_or(previous));
                    app->m_sliderEdit.reset();
                }
            }
        }
        return 0;
    }
    if (message == WM_CLOSE)
    {
        const auto app = reinterpret_cast<Application*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        if (app)
            app->HandleCommand(Exit);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}
}
