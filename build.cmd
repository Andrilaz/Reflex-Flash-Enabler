@echo off
setlocal
where cl.exe >nul 2>nul
if errorlevel 1 (
    echo Open the x64 Native Tools Command Prompt for Visual Studio and run build.cmd.
    exit /b 1
)

pushd "%~dp0" || exit /b 1
if not exist "build" mkdir "build"
cl /nologo /utf-8 /std:c++17 /EHsc /W4 /WX /MT /O2 ^
    "ReflexFlashGUI.cpp" /Fo:"build\ReflexFlashGUI.obj" /Fe:"build\Reflex Flash Enabler.exe" ^
    /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTUAC:"level='requireAdministrator' uiAccess='false'"
set "build_result=%errorlevel%"
popd
exit /b %build_result%

