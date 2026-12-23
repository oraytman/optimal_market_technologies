@echo off
setlocal EnableExtensions
pushd "%~dp0" || exit /b 1
if /i "%~1"=="clean-all" goto fullclean
set "linux=0"
set "windows=0"
if /i not "%~1"=="--with-wsl" goto native
echo [Linux] WSL unit, smoke and sanitizer tests
wsl.exe --exec bash -c "unset BUILD_DIR; bash ./run_logger_tests all && cmake --build build-linux --target logger_smoke && ctest --test-dir build-linux -L smoke --no-tests=error --output-on-failure && bash ./run_logger_tests sanitizers"
if not "%errorlevel%"=="0" set "linux=1"

:native
echo [Windows] MSVC x64 build, unit and smoke tests
call :windows
if not "%errorlevel%"=="0" set "windows=1"
call run-harness.cmd
if not "%errorlevel%"=="0" set "windows=1"
popd
if /i "%~1"=="--with-wsl" (
    if "%linux%"=="0" (echo Linux PASS) else (echo Linux FAILED or unavailable)
)
if "%windows%"=="0" (echo Windows PASS) else (echo Windows FAILED)
if not "%linux%%windows%"=="00" exit /b 1
exit /b 0

:fullclean
call :windows clean-all
set "rc=%errorlevel%"
popd
exit /b %rc%

:windows
setlocal
set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "vsroot="
for /f "usebackq delims=" %%I in (`"%vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "vsroot=%%I"
if not defined vsroot exit /b 1
call "%vsroot%\Common7\Tools\VsDevCmd.bat" -arch=x64 -no_logo || exit /b 1
cd /d "%~dp0" || exit /b 1
if /i "%~1"=="clean-all" (
    cmake -P clean-all.cmake || exit /b 1
    exit /b 0
)
if not defined BUILD_DIR set "BUILD_DIR=build-windows-unit"
if not defined LOGGER_CONFIG set "LOGGER_CONFIG=Release"
set "deps="
if defined GOOGLETEST_ROOT set deps="-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=%GOOGLETEST_ROOT%"
cmake -S . -B "%BUILD_DIR%" -DLOGGER_BUILD_SANITIZERS=OFF -DLOGGER_BUILD_UNIT_TESTS=ON -DBUILD_TESTING=ON %deps% || exit /b 1
cmake --build "%BUILD_DIR%" --config "%LOGGER_CONFIG%" --target logger_demo logger_tests logger_smoke || exit /b 1
if not exist results mkdir results
ctest --test-dir "%BUILD_DIR%" -C "%LOGGER_CONFIG%" --no-tests=error --output-on-failure --output-log "%CD%\results\windows-all.log" --output-junit "%CD%\results\windows-all.xml"
exit /b %errorlevel%
