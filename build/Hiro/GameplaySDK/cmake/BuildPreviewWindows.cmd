@echo off
setlocal
set "HIRO_PREVIEW_VS="
if not exist "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" (
    echo Hiro build error: Visual Studio Installer was not found. Install Visual Studio Build Tools with Desktop development with C++.
    exit /b 1
)
for /f "usebackq delims=" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "HIRO_PREVIEW_VS=%%I"
if not defined HIRO_PREVIEW_VS (
    echo Hiro build error: No Visual Studio installation with x64 C++ tools was found.
    exit /b 1
)
call "%HIRO_PREVIEW_VS%\VC\Auxiliary\Build\vcvarsall.bat" x64 10.0.26100.0 -vcvars_ver=14.44
if errorlevel 1 (
    echo Hiro build error: Could not initialize MSVC 14.44 and Windows SDK 10.0.26100.0. Check the Visual Studio Installer components.
    exit /b 1
)
set "HIRO_PREVIEW_NINJA=%HIRO_PREVIEW_VS%/Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja/ninja.exe"
if not exist "%HIRO_PREVIEW_NINJA%" (
    where.exe /q ninja.exe
    if errorlevel 1 (
        echo Hiro build error: Ninja was not found. Install C++ CMake tools for Windows or add Ninja to PATH.
        exit /b 1
    )
    set "HIRO_PREVIEW_NINJA="
    for /f "delims=" %%I in ('where.exe ninja.exe') do if not defined HIRO_PREVIEW_NINJA set "HIRO_PREVIEW_NINJA=%%I"
)
rem Probe the compiler with the same configuration as the gameplay libraries.
"%~1" -S "%~2" -B "%~3" -G Ninja "-DCMAKE_MAKE_PROGRAM=%HIRO_PREVIEW_NINJA%" -DCMAKE_BUILD_TYPE=Release -DCMAKE_TRY_COMPILE_CONFIGURATION=Release "-DHIRO_ENABLE_CSHARP=%~4" "-DHIRO_ENABLE_VULKAN=%~5" "-DHIRO_GAME_ASSETS=%~6"
if errorlevel 1 exit /b %errorlevel%
if /i "%~4"=="ON" (
    "%~1" --build "%~3" --target HiroNativePlayer HiroManagedGame
) else (
    "%~1" --build "%~3" --target HiroNativePlayer
)
exit /b %errorlevel%
