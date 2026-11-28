@echo off
setlocal
for /f "usebackq delims=" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "HIRO_PREVIEW_VS=%%I"
if not defined HIRO_PREVIEW_VS exit /b 1
call "%HIRO_PREVIEW_VS%\VC\Auxiliary\Build\vcvarsall.bat" x64 10.0.26100.0 -vcvars_ver=14.44
if errorlevel 1 exit /b %errorlevel%
"%~1" -S "%~2" -B "%~3" -G Ninja "-DCMAKE_MAKE_PROGRAM=%HIRO_PREVIEW_VS%/Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja/ninja.exe" -DCMAKE_BUILD_TYPE=Release "-DHIRO_ENABLE_CSHARP=%~4" "-DHIRO_ENABLE_VULKAN=%~5" "-DHIRO_GAME_ASSETS=%~6"
if errorlevel 1 exit /b %errorlevel%
if /i "%~4"=="ON" (
    "%~1" --build "%~3" --target HiroNativePlayer HiroManagedGame
) else (
    "%~1" --build "%~3" --target HiroNativePlayer
)
exit /b %errorlevel%
