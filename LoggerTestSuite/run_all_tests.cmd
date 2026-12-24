@echo off
setlocal EnableExtensions
pushd "%~dp0" || exit /b 1
if /i "%~1"=="demo" goto demo
if /i "%~1"=="--demo" goto demo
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

:demo
call :windows demo
set "rc=%errorlevel%"
popd
exit /b %rc%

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
set "cmakebin=%vsroot%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
if not exist "%cmakebin%\cmake.exe" (
    echo Install Visual Studio C++ CMake tools. 1>&2
    exit /b 1
)
set "PATH=%cmakebin%;%PATH%"
set "CMAKE_GENERATOR="
set "CMAKE_GENERATOR_PLATFORM="
set "CMAKE_GENERATOR_TOOLSET="
if /i "%~1"=="clean-all" (
    cmake -P clean-all.cmake || exit /b 1
    exit /b 0
)
if /i "%~1"=="demo" goto builddemo
if not defined BUILD_DIR set "BUILD_DIR=build-windows-unit"
if not defined LOGGER_CONFIG set "LOGGER_CONFIG=Release"
set "deps="
if not defined GOOGLETEST_ROOT if exist "%BUILD_DIR%\_deps\googletest-src\googlemock\CMakeLists.txt" set "GOOGLETEST_ROOT=%BUILD_DIR%\_deps\googletest-src"
if defined GOOGLETEST_ROOT for %%D in ("%GOOGLETEST_ROOT%") do set "GOOGLETEST_ROOT=%%~fD"
if defined GOOGLETEST_ROOT set deps="-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=%GOOGLETEST_ROOT%"
cmake -S . -B "%BUILD_DIR%" -U GTest_DIR -DCMAKE_DISABLE_FIND_PACKAGE_GTest=ON -DLOGGER_BUILD_SANITIZERS=OFF -DLOGGER_BUILD_UNIT_TESTS=ON -DBUILD_TESTING=ON %deps% || exit /b 1
cmake --build "%BUILD_DIR%" --config "%LOGGER_CONFIG%" --target logger_demo logger_tests logger_smoke || exit /b 1
if not exist results mkdir results
ctest --test-dir "%BUILD_DIR%" -C "%LOGGER_CONFIG%" --no-tests=error --output-on-failure --output-log "%CD%\results\windows-all.log" --output-junit "%CD%\results\windows-all.xml"
exit /b %errorlevel%

:builddemo
if not defined LOGGER_CONFIG set "LOGGER_CONFIG=Release"
if not defined DEMO_BUILD_DIR set "DEMO_BUILD_DIR=build-windows-demo"
set "demoCmake=%vsroot%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if not exist "%demoCmake%" set "demoCmake=cmake.exe"
"%demoCmake%" -S . -B "%DEMO_BUILD_DIR%" -DCMAKE_BUILD_TYPE="%LOGGER_CONFIG%" -DBUILD_TESTING=OFF -DLOGGER_BUILD_UNIT_TESTS=OFF -DLOGGER_BUILD_SANITIZERS=OFF || exit /b 1
"%demoCmake%" --build "%DEMO_BUILD_DIR%" --config "%LOGGER_CONFIG%" --target logger_demo || exit /b 1
set "demoExe=%DEMO_BUILD_DIR%\%LOGGER_CONFIG%\logger_demo.exe"
if not exist "%demoExe%" set "demoExe=%DEMO_BUILD_DIR%\logger_demo.exe"
"%demoExe%"
exit /b %errorlevel%
