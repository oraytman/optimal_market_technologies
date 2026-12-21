@echo off
setlocal EnableExtensions DisableDelayedExpansion
if /i "%~1"=="--help" goto usage
if /i "%~1"=="-h" goto usage
set "useNew=OFF"
set "suffix="
if /i "%~1"=="logger-new.cpp" (
    set "useNew=ON"
    set "suffix=-new"
    shift
) else if /i "%~1"=="logger.cpp" (
    shift
)
if not "%~2"=="" exit /b 2
set "suite=all"
if not "%~1"=="" set "suite=%~1"
set "filter=unit"
if /i "%suite%"=="regression" set "filter=regression"
if /i "%suite%"=="defects" set "filter=defects"
if /i "%suite%"=="clean" goto start
if /i "%suite%"=="all" goto start
if "%filter%"=="unit" (
    echo Unknown suite. Use all, regression, defects or clean. 1>&2
    exit /b 2
)
:start
pushd "%~dp0" || exit /b 1
set "build=build-windows-unit"
if defined BUILD_DIR set "build=%BUILD_DIR%"
set "config=Release"
if defined LOGGER_CONFIG set "config=%LOGGER_CONFIG%"
set "jobs=1"
if defined JOBS set "jobs=%JOBS%"
if /i "%suite%"=="clean" if not exist "%build%\CMakeCache.txt" (
    popd
    exit /b 0
)
set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "vsroot="
if exist "%vswhere%" for /f "usebackq delims=" %%I in (`"%vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "vsroot=%%I"
if not defined vsroot goto tools
call "%vsroot%\Common7\Tools\VsDevCmd.bat" -arch=x64 -no_logo
if errorlevel 1 goto done
cd /d "%~dp0" || goto done
:tools
where cmake >nul 2>&1
if errorlevel 1 (
    echo CMake 3.21 or newer is required. Install Visual Studio C++ CMake tools. 1>&2
    popd
    exit /b 1
)
if /i "%suite%"=="clean" goto clean
set "deps="
if defined GOOGLETEST_ROOT set deps="-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=%GOOGLETEST_ROOT%"
cmake -S . -B "%build%" -DLOGGER_USE_NEW=%useNew% -DLOGGER_BUILD_SANITIZERS=OFF %deps%
if errorlevel 1 goto done
cmake --build "%build%" --config "%config%" --parallel "%jobs%" --target logger_tests
if errorlevel 1 goto done
if not exist results mkdir results
if errorlevel 1 goto done
set "report=%CD%\results\windows%suffix%-%filter%"
set "exclude="
if "%filter%"=="unit" set "exclude=-LE defects"
ctest --test-dir "%build%" -C "%config%" -L "^%filter%$" %exclude% --no-tests=error --output-on-failure --output-log "%report%.log" --output-junit "%report%.xml"
goto done
:clean
cmake --build "%build%" --parallel 1 --target clean_all_binaries
:done
set "status=%errorlevel%"
popd
exit /b %status%
:usage
echo Default and all exclude known defects. Use defects to run them explicitly.
echo Usage: .\run.cmd [logger.cpp ^| logger-new.cpp] [all ^| regression ^| defects ^| clean]
exit /b 0
