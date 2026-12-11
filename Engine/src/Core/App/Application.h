#pragma once

#include "ProjectSettings.h"

class ManagedGame;

#include <chrono>
#include <cstdint>
#include <deque>
#include <optional>

namespace Hiro
{
class NativePlayerModule;
enum class LogLevel;
class Application
{
public:
    ~Application();

    bool Initialize(HINSTANCE instance, const std::filesystem::path& projectPath,
        const ProjectSettings& settings, NativePlayerModule& nativePlayer, ManagedGame* managedGame);
    void Show(int showCommand) const;
    void StartReloadedPreview();
    bool TranslateShortcut(MSG& message);
    bool IsEditorMinimized() const;
    float ElapsedSeconds() const;
    bool Render(const ClearColor& color, const std::array<float, 2>& gameplayOffset = {},
        const Camera2D* camera = nullptr);
    const Camera2D& ProjectCamera() const { return m_camera; }
    bool IsPlatformer() const { return m_savedSettings.platformer; }
    bool UsesManagedPlayer() const { return m_managedPlayer; }
    bool HasPlayerScript() const { return !m_playerScriptRemoved; }
    GoalScript GoalScriptBinding() const { return m_goalScript; }
    const SceneScripts& ComponentScripts() const { return m_componentScripts; }
    bool HasPlayerFieldFocus() const;
    const PlayerControls& PlatformerControls() const { return m_playerControls; }
    bool IsPreviewActive() const;
    bool IsPlaying() const;
    float PlayerSpeedMultiplier() const { return m_playerSpeedPercent / 100.0f; }
    void RestartPreview();
    void ShowGoalResult(bool reached);
    std::array<float, 2> ResolveMovement(const std::array<float, 2>& current,
        const std::array<float, 2>& desired) const;
    bool HasReachedGoal(const std::array<float, 2>& offset) const;
    std::optional<std::array<float, 2>> CheckpointAt(const std::array<float, 2>& offset) const;
    bool IsAtWorldFloor(float verticalOffset) const;
    bool TestPreviewControls();

private:
    using Clock = std::chrono::steady_clock;

    static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK ViewportProc(HWND window, UINT message, WPARAM wParam,
        LPARAM lParam, UINT_PTR subclass, DWORD_PTR data);
    bool CreateScenePanels();
    bool CreateAssetsPanel();
    void RefreshAssets();
    std::filesystem::path AssetDirectory() const;
    bool CheckAssetDirectory(bool createRoot = false) const;
    void OpenAsset(int index);
    void OpenAssetFolder(const std::filesystem::path& fragment);
    size_t ScriptDropTarget(POINT point) const;
    struct AssetScript { bool goal; bool managed; std::string file; };
    std::optional<AssetScript> BindableAssetScript(int index) const;
    bool CanAttachComponent(size_t selection, const std::string& file) const;
    void AssignAssetScript(const AssetScript& script, size_t selection = 0);
    size_t MeshAtViewportPoint(POINT cursor) const;
    void ShowScriptDropHint(bool valid);
    bool HandlePlayerScriptDrag(UINT message, LPARAM lParam);
    void RefreshPlayerFields();
    void ReadPlayerFields();
    void SetKeyCapture(int index);
    void ApplyPlayerFields();
    void ShowAssetMenu(POINT point);
    void ShowSceneAddMenu(POINT point);
    void ImportAsset();
    enum class AssetKind { CSharp, Cpp };
    void CreateAssetFile(AssetKind kind);
    void CreateAssetFolder();
    bool IsAssetFolder(int index) const;
    bool RenameAssetFolder(int index, std::wstring_view name);
    void SelectAsset(const std::wstring& name);
    bool CreateConsolePanel();
    enum class ProjectDialog { Open, New, SaveAs };
    void ChooseProject(ProjectDialog action);
    bool SaveCurrentProject();
    void RunSavedProject();
    enum class BuildAction { Play, Run, Export };
    bool PrepareEditorPlay(BuildAction action = BuildAction::Play);
    struct PreviewBuild
    {
        BuildAction action;
        HANDLE process;
        std::filesystem::path output;
        std::optional<std::filesystem::file_time_type> priorStamp;
        Clock::time_point started;
    };
    bool FinishPreviewBuild(const PreviewBuild& build);
    void ContinueStandaloneAction(BuildAction action, const std::filesystem::path& gameplayBinaries);
    void PollPreviewBuild();
    enum class BuildState { Idle, Building, Cached, Succeeded, Failed };
    void ShowBuildState(BuildState state, std::optional<Clock::duration> elapsed = std::nullopt);
    bool ZoomViewportAt(POINT screenPoint, int wheelDelta);
    bool LaunchSavedProject(const std::filesystem::path& executable, const std::filesystem::path& gameplayBinaries);
    void ExportSavedProject();
    bool ChooseSavedVersion(const wchar_t* title);
    bool ConfirmProjectChange();
    void UpdateProjectControls();
    void UpdateProjectTitle();
    bool HasUnsavedChanges() const;
    void RefreshConsole(bool force = false);
    void CopyConsole();
    void ReadInspectorValues();
    void ApplyInspectorNumber(std::size_t index);
    void ShowInspectorSelection();
    void RefreshComponentValue();
    void ApplyComponentValue();
    void SetSelectedTint(COLORREF tint);
    void RefreshSceneList();
    bool ToggleSceneGroup(std::optional<bool> expanded = std::nullopt);
    void SyncSceneListSelection();
    MeshSettings& SelectedMesh();
    struct SceneEdit
    {
        std::array<int, 3> tint;
        MeshSettings primary;
        std::vector<MeshSettings> extra;
        size_t player;
        std::uint32_t obstacles;
        int goal;
        int checkpoint;
        bool managedPlayer;
        bool playerScriptRemoved;
        GoalScript goalScript;
        SceneScripts componentScripts;
        Camera2D camera;
        bool operator==(const SceneEdit&) const = default;
    };
    SceneEdit CurrentSceneEdit() const;
    void RecordSceneEdit(SceneEdit previous);
    void RestoreSceneEdit(bool redo);
    void UpdateEditMenu() const;
    bool SelectGraphicsApi(GraphicsApi api);
    void HandleCommand(UINT command);
    void UpdateTransport() const;
    void CaptureLayout();
    void LayoutEditor();
    void LoadPanelLayout();
    void ResetPanelLayout();
    void SavePanelLayout() const;
    enum class PanelDivider { None, Scene, Inspector, Assets, AssetFolders, Bottom };
    PanelDivider DividerAt(POINT point) const;
    int AssetsPanelWidth(int clientWidth) const;
    int AssetFoldersDivider(int clientWidth) const;
    int BottomPanelHeight(int clientHeight) const;
    bool HandlePanelResize(UINT message, LPARAM lParam);

    HWND m_window = nullptr;
    bool m_skipPreviewBuild = false;
    NativePlayerModule* m_nativePlayer = nullptr;
    ManagedGame* m_managedGame = nullptr;
    std::string m_loadedManagedFingerprint;
    std::string m_loadedPreviewFingerprint;
    HACCEL m_shortcuts = nullptr;
    bool m_titleDirty = false;
    HWND m_viewport = nullptr;
    std::array<HWND, 6> m_viewportToolbar{};
    HWND m_play = nullptr;
    HWND m_pause = nullptr;
    HWND m_stop = nullptr;
    HWND m_previewStatus = nullptr;
    HWND m_buildStatus = nullptr;
    HWND m_buildProgress = nullptr;
    bool m_showViewportGrid = true;
    bool m_showGameBackground = false;
    bool m_snapToViewportGrid = false;
    BuildState m_buildState = BuildState::Idle;
    std::optional<PreviewBuild> m_previewBuild;
    bool m_goalResultShown = false;
    HWND m_console = nullptr;
    HWND m_consoleLabel = nullptr;
    struct EditorControl
    {
        HWND window;
        RECT original;
    };
    std::vector<EditorControl> m_layout;
    PanelDivider m_activeDivider = PanelDivider::None;
    int m_sceneWidth{};
    int m_inspectorWidth{};
    int m_assetsWidth{};
    int m_assetFoldersDivider{};
    int m_bottomPanelHeight{};
    int m_dividerGrabOffset = 0;
    HWND m_assets = nullptr;
    HWND m_assetFolders = nullptr;
    HWND m_assetSearch = nullptr;
    std::array<HANDLE, 2> m_assetIcons{};
    bool m_assetsListView = false;
    HWND m_assetLocation = nullptr;
    HWND m_assetUp = nullptr;
    HWND m_sceneList = nullptr;
    HWND m_sceneAdd = nullptr;
    HWND m_sceneSearch = nullptr;
    HWND m_nameField = nullptr;
    HWND m_renameButton = nullptr;
    HWND m_inspectorTitle = nullptr;
    HWND m_transformHeading = nullptr;
    HWND m_addComponent = nullptr;
    HWND m_componentChoice = nullptr;
    HWND m_componentValue = nullptr;
    HWND m_inspectorReset = nullptr;
    HWND m_inspectorTint = nullptr;
    std::array<COLORREF, 16> m_customColors{};
    HWND m_inspectorPlayer = nullptr;
    HWND m_inspectorObstacle = nullptr;
    HWND m_inspectorGoal = nullptr;
    HWND m_playerScript = nullptr;
    HWND m_removeScript = nullptr;
    std::array<HWND, 5> m_playerFieldLabels{};
    std::array<HWND, 5> m_playerFields{};
    std::array<HWND, 3> m_keyCaptureButtons{};
    int m_keyCapture = -1;
    std::optional<AssetScript> m_draggedPlayerScript;
    size_t m_sceneSelection = 0;
    bool m_cameraSelected = false;
    bool m_platformsExpanded = true;
    bool m_sceneExpanded = true;
    std::deque<SceneEdit> m_undo;
    std::deque<SceneEdit> m_redo;
    std::optional<SceneEdit> m_sliderEdit;
    std::optional<SceneEdit> m_dragEdit;
    POINT m_dragStart{};
    std::array<int, 2> m_dragPosition{};
    std::optional<std::array<int, 2>> m_cameraPanOrigin;
    enum class DragAxis { Free, Horizontal, Vertical };
    DragAxis m_dragAxis = DragAxis::Free;
    std::filesystem::path m_assetFolder;
    std::vector<std::filesystem::path> m_visibleAssets;
    std::vector<std::filesystem::path> m_visibleFolders;
    std::uint64_t m_logRevision = 0;
    std::optional<LogLevel> m_consoleFilter;
    std::array<HWND, 5> m_inspectorSliders{};
    std::array<HWND, 5> m_inspectorLabels{};
    std::array<HWND, 5> m_inspectorNumbers{};
    std::array<int, 3> m_backgroundTint{};
    MeshSettings m_primaryMesh;
    std::vector<MeshSettings> m_extraMeshes;
    size_t m_playerMesh = 0;
    std::uint32_t m_obstacles = 0;
    int m_goalMesh = -1;
    int m_checkpointMesh = -1;
    std::filesystem::path m_projectPath;
    ProjectSettings m_savedSettings;
    bool m_managedPlayer = false;
    bool m_playerScriptRemoved = false;
    GoalScript m_goalScript = GoalScript::FollowPlayer;
    SceneScripts m_componentScripts;
    PlayerControls m_playerControls;
    Camera2D m_camera;
    int m_playerSpeedPercent = 100;
    HMENU m_zoomMenu = nullptr;
    HMENU m_speedMenu = nullptr;
    HMENU m_fileMenu = nullptr;
    HMENU m_editMenu = nullptr;
    HMENU m_sceneMenu = nullptr;
    HMENU m_menuRoot = nullptr;
    HMENU m_windowMenu = nullptr;
    void OpenToolbarMenu(UINT index);
    HFONT m_editorFont = nullptr;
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
