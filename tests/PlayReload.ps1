param(
    [Parameter(Mandatory)][string]$Editor,
    [string]$ArtifactDirectory = 'build/play-reload',
    [switch]$CaptureScreenshot
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class HiroPlayTest {
    [StructLayout(LayoutKind.Sequential)] public struct Rect { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string kind, string name);
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr window, int id);
    [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr window);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr window, uint message, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr window, int mode);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr window, out Rect bounds);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr window, IntPtr dc, uint flags);
    [DllImport("user32.dll", EntryPoint="SendMessageW", CharSet=CharSet.Unicode)]
    public static extern IntPtr ReadText(IntPtr window, uint message, IntPtr capacity, StringBuilder text);
    [DllImport("user32.dll", EntryPoint="SendMessageW", CharSet=CharSet.Unicode)]
    public static extern IntPtr FindLog(IntPtr window, uint message, IntPtr start, string prefix);
}
"@

$editorPath = (Resolve-Path $Editor).Path
$artifacts = (New-Item -ItemType Directory -Force $ArtifactDirectory).FullName
$fixture = (New-Item -ItemType Directory (Join-Path $artifacts ("fixture-" + [guid]::NewGuid()))).FullName
$assets = (New-Item -ItemType Directory (Join-Path $fixture 'Assets')).FullName
$sample = Join-Path $PSScriptRoot '../SamplePlatformer'
$projectName = (Split-Path -Leaf $fixture) + '.hiro'
$project = Join-Path $fixture $projectName
Copy-Item (Join-Path $sample 'MixedPlatformer.hiro') $project
$fixtureText = [IO.File]::ReadAllText($project).Replace('renderer=dx12', 'renderer=dx11')
# Start over the middle platform. GameplaySmoke covers the full route from spawn.
$fixtureText = $fixtureText.Replace('mesh_position=-46,-34', 'mesh_position=25,-12').
    Replace('quad=76,-12,65,0,35', 'quad=62,-12,65,0,35').
    Replace('quad=83,9,25,0', 'quad=64,9,25,0').
    Replace('GrovePlayer.cpp', 'Scripts/GrovePlayer.cpp').
    Replace('GroveCheckpoint.cs', 'Scripts/GroveCheckpoint.cs')
[IO.File]::WriteAllText($project, $fixtureText)
foreach ($source in @('Player.cpp', 'Player.h', 'Goal.cs')) {
    Copy-Item (Join-Path $sample "Assets/$source") $assets
}
$scripts = (New-Item -ItemType Directory (Join-Path $assets 'Scripts')).FullName
foreach ($source in @('GrovePlayer.cpp', 'GroveCheckpoint.cs')) {
    Copy-Item (Join-Path $sample "Assets/$source") $scripts
}
$player = Join-Path $assets 'Player.cpp'
$goal = Join-Path $assets 'Goal.cs'
$native = [IO.File]::ReadAllText($player)
$managed = [IO.File]::ReadAllText($goal)
$native = $native.Replace('moveSpeed = 0.8f', 'moveSpeed = 1.0f')
$managed = $managed.Replace('Goal reached!', 'Mixed reload test reached the goal!')
[IO.File]::WriteAllText($player, "#error HIRO_INTENTIONAL_TEST" + [Environment]::NewLine + $native)
[IO.File]::WriteAllText($goal, $managed)

function Wait-For($description, [scriptblock]$condition) {
    $timeout = [Diagnostics.Stopwatch]::StartNew()
    while ($timeout.Elapsed.TotalSeconds -lt 45) {
        if ($process.HasExited) { throw "Editor exited while waiting for $description." }
        if (& $condition) { return }
        Start-Sleep -Milliseconds 50
    }
    $buildStatus = if ($window -ne 0) { Read-Status 202 } else { 'Editor unavailable' }
    throw "Timed out waiting for $description. Build status: $buildStatus. Project: $project"
}

function Read-Status([int]$id) {
    $buffer = [Text.StringBuilder]::new(128)
    [void][HiroPlayTest]::ReadText([HiroPlayTest]::GetDlgItem($window, $id), 0x0d, 128, $buffer)
    $buffer.ToString()
}

function Send-Command([int]$id) {
    if (![HiroPlayTest]::PostMessageW($window, 0x111, $id, 0)) { throw "Could not post command $id." }
}

function Has-Log([string]$prefix) {
    [HiroPlayTest]::FindLog($console, 0x18f, -1, $prefix).ToInt32() -ge 0
}

$process = Start-Process $editorPath -ArgumentList ('--editor --project "' + $project + '"') -WindowStyle Hidden -PassThru
$window = [IntPtr]::Zero
try {
    Wait-For 'editor controls' {
        $script:window = [HiroPlayTest]::FindWindow('HiroEditorWindow', "Hiro | $projectName")
        $window -ne 0 -and [HiroPlayTest]::GetDlgItem($window, 200) -ne 0
    }
    [void][HiroPlayTest]::ShowWindow($window, 4)
    $console = [HiroPlayTest]::GetDlgItem($window, 200)
    $play = [HiroPlayTest]::GetDlgItem($window, 100)
    Send-Command 100
    Wait-For 'inline build progress' { (Read-Status 202) -eq 'Building gameplay...' }
    Wait-For 'native build failure and compiler diagnostic' {
        (Read-Status 202) -like 'Build failed*' -and [HiroPlayTest]::IsWindowEnabled($play) -and (Has-Log '[ERROR]')
    }
    if (Has-Log '[INFO] Play started.') { throw 'Play started with invalid C++ code.' }

    [IO.File]::WriteAllText($player, $native)
    [IO.File]::WriteAllText($goal, "#error HIRO_MANAGED_INTENTIONAL_TEST" + [Environment]::NewLine + $managed)
    Send-Command 100
    Wait-For 'managed build progress' { (Read-Status 202) -eq 'Building gameplay...' }
    Wait-For 'managed build failure' { (Read-Status 202) -like 'Build failed*' -and [HiroPlayTest]::IsWindowEnabled($play) }
    if (Has-Log '[INFO] Play started.') { throw 'Play started with invalid C# code.' }

    [IO.File]::WriteAllText($goal, $managed)
    Send-Command 100
    Wait-For 'successful reload and Play' { Has-Log '[INFO] Play started.' }
    Wait-For 'native component BeginPlay' { Has-Log '[INFO] Native component started on the grove player.' }
    Wait-For 'managed component BeginPlay' { Has-Log '[INFO] Managed component started on the grove checkpoint.' }
    Wait-For 'C++ component setting' { Has-Log '[INFO] Native component value: 7' }
    Wait-For 'C# component setting' { Has-Log '[INFO] Managed component value: 12' }
    if ((Read-Status 202) -notlike 'Build succeeded*') { throw 'Expected a fresh build.' }
    Wait-For 'the checkpoint message' { Has-Log '[INFO] Checkpoint reached.' }
    [void][HiroPlayTest]::PostMessageW($window, 0x100, 32, 0)
    [void][HiroPlayTest]::PostMessageW($window, 0x100, 68, 0)
    Start-Sleep -Milliseconds 390
    [void][HiroPlayTest]::PostMessageW($window, 0x101, 68, 0)
    [void][HiroPlayTest]::PostMessageW($window, 0x101, 32, 0)
    Wait-For 'the updated C# Goal message' { Has-Log '[INFO] Mixed reload test reached the goal!' }
    Wait-For 'the restart hint in Console' { Has-Log '[INFO] Goal reached! Press R to restart.' }
    if ([HiroPlayTest]::FindWindow('HiroEditorWindow', "Hiro | $projectName") -ne $window) {
        throw 'Goal completion changed the editor title or window.'
    }
    if ($CaptureScreenshot) {
        $bounds = New-Object HiroPlayTest+Rect
        [void][HiroPlayTest]::GetWindowRect($window, [ref]$bounds)
        $bitmap = [Drawing.Bitmap]::new($bounds.Right - $bounds.Left, $bounds.Bottom - $bounds.Top)
        try {
            $graphics = [Drawing.Graphics]::FromImage($bitmap)
            try {
                $dc = $graphics.GetHdc()
                try {
                    if (![HiroPlayTest]::PrintWindow($window, $dc, 2)) { throw 'Screenshot capture failed.' }
                } finally { $graphics.ReleaseHdc($dc) }
            } finally { $graphics.Dispose() }
            $bitmap.Save((Join-Path $artifacts 'PlayReload.png'))
        } finally { $bitmap.Dispose() }
    }

    Send-Command 102
    Wait-For 'Stop' { [HiroPlayTest]::IsWindowEnabled($play) }
    Send-Command 100
    Wait-For 'cache reuse' { (Read-Status 202) -eq 'Build up to date' }
    if ([HiroPlayTest]::FindWindow('HiroEditorWindow', "Hiro | $projectName") -ne $window) {
        throw 'The editor window changed during Play.'
    }
    'Verified C++ and C# build failures, mixed-language reload, goal reach, cache reuse and the original editor window.'
} finally {
    if ($window -ne 0) { [void][HiroPlayTest]::PostMessageW($window, 0x10, 0, 0) }
    if (!$process.WaitForExit(3000)) { Stop-Process -Id $process.Id }
    $process.Dispose()
}
