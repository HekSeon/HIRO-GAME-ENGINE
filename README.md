# Hiro v1.0.0

Hiro is a Windows 2D game engine and editor that runs C++ and C# scripts in the same scene.

![The Amber Grove sample scene in the Hiro editor](design/hiro-editor.png)

## Windows package

1. Open `HIROEngine.exe` from the package folder at `build/Hiro`.
2. In the project picker labeled **Proje seçin** (Select a project), open `Projects/SamplePlatformer/Sample.hero`. The picker also accepts `.hiro` projects.
3. Press **Play** in the editor. To launch the sample as a standalone game, open `HiroSample.exe` from the package folder.

Use **A/D** or **Left/Right** to move, **Space** to jump, and **R** to restart. C++ handles player movement, and C# runs the goal behavior.

In **Assets → Textures**, open the Amber Grove background, tree, foliage, and platform stone bitmaps. Save edits to the same BMP files to see them in the scene. The sample accepts bitmaps up to 256 × 256 pixels and treats pure magenta as transparent.

Keep the package DLLs and project folders alongside the executables. The package requires Windows x64 and .NET 10 x64. To rebuild scripts in the editor, install the Visual Studio C++ tools, Windows SDK 10.0.26100.0, CMake, Ninja, and the .NET 10 SDK.

To install the package from an existing CMake build, run `cmake --install <build-directory> --prefix build/Hiro`. To open the sample from the source checkout, run the following command with the engine executable available.

```powershell
.\HIROEngine.exe --editor --project SamplePlatformer/MixedPlatformer.hiro
```

The editor supports DirectX 11, DirectX 12, OpenGL and optional Vulkan. Script assignment in this release uses the Player and Goal entry points.

Run `./tests/PlayReload.ps1 -Editor <path-to-HIROEngine.exe>` from an interactive Windows desktop with C# build support to verify Play reload and cache behavior. The test creates its own project copy. Pass `-CaptureScreenshot` to save an image of the running scene.

Run `ctest --test-dir <build-directory> --output-on-failure` to verify gameplay and render the sample scene in the editor and standalone player. The graphics tests cover DX11, DX12, OpenGL and Vulkan when configured with `HIRO_ENABLE_VULKAN=ON`.

Game code builds in the background for Play, Run Project, and Export Game. The toolbar shows build status, and compiler errors appear in Console.
Completed builds show the elapsed time. **Build up to date** means the existing build was reused.
The Console filter buttons show total warnings and errors in the current log history. Click an active filter again to show all entries.
The Play build checks C++ helper headers under Assets. If sources change during compilation, press Play again to build the latest edits.

Play builds the open project's `Assets/Player.cpp`, `Goal.cpp`, `Player.cs` and `Goal.cs` entry points and uses the bundled equivalents for missing files. Native scripts can also provide `Player.h` and `Goal.h` in the same folder. Each project's preview keeps its own build cache.
Add C# helper classes anywhere under the project's Assets folder. Play compiles them with the Player and Goal entry points and reloads changes in the same editor window.
C++ helper implementations (`.cpp`, `.cc`, `.cxx`) under Assets are compiled into the same gameplay module as the native entry points.

Use the editor's **Window** menu to focus the Scene, Assets or Console panel.
Use **Search scene** to filter objects by name. Clear the query to show the full scene list.
Click **+** in the Scene panel or right-click the scene list to add a triangle or plane.
Edit the object name at the top of the Inspector and press **Enter** or **Rename**. **F2** in Scene focuses the name, and **Esc** discards an unsubmitted edit.
Use **Window → Viewport Grid** to toggle the world grid while editing. Play and Pause hide the grid.
Select a mesh and drag its orange or green viewport handle to move it along one axis. Ctrl+Z undoes the drag.
Use **Window → Snap to Grid**, or hold **Ctrl** while dragging, to align moved axes to the viewport grid.
Scroll over the viewport while editing to zoom the camera around the cursor. Save the project to keep the new camera view.
Drag with the middle mouse button to pan, or press **Escape** during the gesture to cancel. **Window → Reset Camera View** returns to the default center and zoom.
Select a mesh and press **Ctrl+F** to center and frame it in the viewport.
The Viewport toolbar exposes **Grid**, **Snap**, and **Frame** next to the scene.
Choose **BG: Edit** for a steady charcoal canvas or **BG: Game** to preview the project background and tint while editing.
Type exact transform or background tint values in the Inspector and press **Enter** to apply them. **Ctrl+Z** undoes the edit.
Use **Window → Assets List View** to switch the Assets browser between cards and a compact list.
C++ source and headers use amber **C++** icons. C# sources use purple **C#** icons.
Double-click a source file or choose **Open Script** to edit it in Windows. Hiro uses Notepad when the file has no working edit action.
Use **New Folder** from the Assets context menu to make and open a subfolder.
Drop a Player or Goal script onto its mesh in the viewport, its Scene row, or its selected Inspector. The toolbar shows when you can release the script. **Escape** cancels the drag.
Select a Player or Goal script in Assets and press **Shift+F10** or right-click, then choose **Assign to Player** or **Assign to Goal**.
While editing, **Ctrl+Z** and **Ctrl+Y** undo and redo script assignments and removals.
Select an Assets folder and press **F2** or choose **Rename Folder** to edit its name in place.
Drag the vertical divider lines to resize the Scene, Inspector, Assets and Console panels.
Drag the horizontal divider above Assets and Console to set the height of the bottom row.
Hiro remembers the panel sizes between sessions in `%LOCALAPPDATA%/Hiro/EditorLayout.ini`.
Choose **Window → Reset Panel Layout** to restore and save the default sizes.

The Assets browser shows folders on the left and file cards on the right. Double-click a folder to browse it, or use the search box to filter the cards in the current folder. Right-click inside the Assets browser and choose **New Folder** or **New Script** to create an item in the current folder.

## Build and install

From an x64 Visual Studio developer shell with the Windows SDK and the x64 .NET 10 SDK installed:

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
cmake --install build --config Release --prefix out/hiro
```

A Release installation uses the Microsoft Visual C++ runtime. With C# enabled, it also requires the x64 .NET 10 runtime. Configure with `-DHIRO_ENABLE_CSHARP=OFF` to build without .NET.

The installed editor uses its bundled `GameplaySDK` and keeps Play builds in `%LOCALAPPDATA%/Hiro/PreviewBuilds`. Install the Visual Studio C++ toolchain, Windows SDK, CMake and the x64 .NET 10 SDK to rebuild gameplay on another machine.

## Play the obstacle course

From the source checkout with the engine executable available:

```powershell
.\HIROEngine.exe --project Game/ObstacleCourse.hiro
.\HIROEngine.exe --editor --project Game/ObstacleCourse.hiro
```

Use the arrow keys to steer the triangle around the wall and reach the square on the right. Press **R** to restart. In the editor, press **Play** to test in the viewport or **F6** to launch a separate game window. Pass `--dx11` or `--opengl` to override the sample's DirectX 12 setting. The OpenGL backend uses the Windows compatibility context.

## Play the sample platformer

After editing gameplay code in the Hiro source workspace, press **Play**. Hiro shows compilation progress, builds the gameplay modules and loads them in the current editor window. Unchanged gameplay inputs reuse the last successful build. Compiler warnings and errors appear in the editor Console. The full output is recorded under `build/editor-preview` in `build.log`. Changes to editor or renderer C++ source require a regular engine build.

Press **F6** to run the saved project in a separate window with the latest gameplay build.

Open `SamplePlatformer/Sample.hiro` from the editor and press **Play**, or pass it to `HIROEngine.exe --project`. Use **A/D** or **Left/Right** to move, **Space**, **W** or **Up** to jump, and **R** to restart. Jump across the three platforms to reach the goal. The project and its local `Assets` folder are together at the repository root.
Open `SamplePlatformer/MixedPlatformer.hiro` to see C++ Player movement and the C# Goal behavior in the same scene. Both variants share the same Assets folder.
The mixed sample uses the Amber Grove pixel-art theme. Its stone platforms follow the scene's collision geometry, and the same theme appears in Play and the standalone game.
The flag marks the checkpoint. Land there to activate it and respawn there after falling. Select a solid platform and use **Add Component → Set Checkpoint** to move it. Save to keep the assignment, or press **R** during Play to restart the course from the beginning.
Create a C++ or C# script in the project's top-level Assets folder, select the script in Assets, and choose **Add Component → Attach** on a selected scene object. Play and standalone runs call each attached script's BeginPlay hook with its zero-based scene object index. C++ scripts use `HIRO_BEGIN_PLAY_COMPONENT(Name)` from `Hiro/Component.h`. C# scripts define a public static `BeginPlay(uint objectIndex)` on `Hiro.Components.Name`. The filename stem and component name must match.
You can also drag the script onto an object in Scene or the viewport, or drop it into the selected object's Inspector.
Select a component in the Inspector, enter an integer, and click **Apply** or press **Enter**. To receive that value, use `HIRO_BEGIN_PLAY_COMPONENT_WITH_VALUE(Name)` in C++ or `BeginPlay(uint objectIndex, int value)` in C#.

While stopped, drag **Player.cs** or **Player.cpp** from Assets onto the Player row in Scene or into its Inspector. The Inspector shows the assigned script, speed and jump height as percentages, and separate move-left, move-right and jump bindings. Enter letters, digits, arrow names, Space, or **Auto** for the default keys. **R** is reserved for restart. Save the project to keep the assignment and values. The bundled scripts are compiled when Hiro builds. A build with C# disabled uses the native controller.

Drag **Goal.cs** or **Goal.cpp** onto the Goal row or its Inspector to choose its handler independently of the player. Use **Remove** in either Inspector to detach its script. Existing projects without a goal assignment use the player's script language until you choose a goal script.

During **Play**, edit the player fields and press **Enter** to apply them. Left-click a keyboard button to capture the next supported key, or right-click it to choose from the key menu. Right-click **Scene** to add a triangle or a flat plane.

Hold **Shift** while dragging a mesh in the stopped editor viewport to move it along one axis.

To set the 2D camera, add `camera=x,y,zoom` to a `.hiro` project. The center coordinates range from −100 to 100 in scene units, and zoom ranges from 50% to 200%. For example, `camera=25,0,150` centers the view to the right at 150% zoom. Existing projects default to `camera=0,0,100`.

C++ gameplay code can include `<Hiro/Camera2D.h>` and adjust the camera in `Hiro::Game::UpdateCamera` in `Game/Native/BackgroundScript.h`. The callback receives the saved camera each frame. For example, set `camera.position = {25, 0};` and `camera.zoomPercent = 150;` to override the gameplay view. Press Play to build and load changes to the callback.

With C# enabled, `Hiro.Game.BackgroundScript.UpdateCamera` in `Game/Managed/BackgroundScript.cs` receives the camera after the C++ callback. Use its `ref Camera2D` argument to update `X`, `Y`, or `ZoomPercent` before rendering. Press Play to load the updated assembly.

## Log from gameplay code

C# code can import `Hiro.Engine` to write to the editor console and terminal:

```csharp
using Hiro.Engine;

Log.Info("Player spawned.");
Log.Warning("Spawn point is obstructed.");
Log.Error("Could not load the player.");
```

The editor and terminal show warnings in yellow and errors in red. Use **Warnings** or **Errors** to filter the Console. Click the active filter again to restore the full log. **Copy** copies the visible entries.

To change the saved zoom in the editor, select **Edit → Engine Settings → Camera Zoom** and save the project. The presets preserve the camera center.

## Export an edited game

Open a saved project in a Release editor and select **File → Export Game**. Hiro builds current gameplay inputs if needed and creates a **-Build** folder next to the project with the saved scene, local assets and runtime binaries. Open **Play.cmd** inside that folder. Exports use the same runtime requirements as the editor that created them.

## Vulkan renderer

With the Vulkan SDK installed, configure an opt-in build with `-DHIRO_ENABLE_VULKAN=ON`. This build also needs the Vulkan loader and a device with Win32 presentation support. Select Vulkan from **Edit → Engine Settings → Graphics API**, or pass `--vulkan`. The Vulkan SDK must include glslc. Hiro compiles and embeds the SPIR-V shaders when building.
