@echo off
setlocal EnableExtensions
pushd "%~dp0" || exit /b 1
set "linux=0"
if /i "%~1"=="--with-wsl" (
    wsl.exe --exec bash ./run_all_tests.sh || set "linux=1"
    call :native
) else (
    call :native %*
)
set "rc=%errorlevel%"
popd
if not "%linux%"=="0" exit /b 1
exit /b %rc%

:native
set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "vsroot="
for /f "usebackq delims=" %%I in (`"%vswhere%" -latest -version 18 -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "vsroot=%%I"
if not defined vsroot (
    echo Visual Studio 2026 C++ tools required. 1>&2
    exit /b 1
)
"%vsroot%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" -P run_all_tests.sh -- %*
exit /b %errorlevel%
