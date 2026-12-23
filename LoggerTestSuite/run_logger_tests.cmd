@echo off
setlocal EnableExtensions DisableDelayedExpansion
if /i "%~1"=="--help" goto usage
if /i "%~1"=="-h" goto usage
set "suite=all"
if not "%~1"=="" set "suite=%~1"
set "filter=unit"
if /i "%suite%"=="regression" set "filter=regression"
if /i "%suite%"=="defects" set "filter=defects"
if /i "%suite%"=="clean" goto start
if /i "%suite%"=="all" goto start
if /i "%suite%"=="harness" goto harness
if /i "%suite%"=="" goto start
if "%filter%"=="unit" (
    echo Unknown suite. Use all, regression, defects, harness or clean. 1>&2
    exit /b 2
)
:start
if /i not "%suite%"=="clean" echo $PSStyle WARNING: TSan and UBSan are not supported in MSVC. Use Linux or WSL for both. 1>&2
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
cmake -S . -B "%build%" -DLOGGER_BUILD_SANITIZERS=OFF %deps%
if errorlevel 1 goto done
cmake --build "%build%" --config "%config%" --parallel "%jobs%" --target logger_tests
if errorlevel 1 goto done
if not exist results mkdir results
if errorlevel 1 goto done
set "report=%CD%\results\windows-%filter%"
set "exclude="
if "%filter%"=="unit" set "exclude=-LE defects"
ctest --test-dir "%build%" -C "%config%" -L "^%filter%$" %exclude% --no-tests=error --output-on-failure --output-log "%report%.log" --output-junit "%report%.xml"
:harness
if not exist results mkdir results
set "report=results\windows-harness.log"
echo WARNING: TSan and UBSan are not supported in MSVC in this suite for native Windows 11. Use Linux or WSL for both. > "%report%"
type "%report%" 1>&2
set "vsroot="
for /f "usebackq delims=" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "vsroot=%%I"
if not defined vsroot goto failed
call "%vsroot%\Common7\Tools\VsDevCmd.bat" -arch=x64 -no_logo || goto failed
cd /d "%~dp0" || goto failed
if not exist build-windows-sanitizers mkdir build-windows-sanitizers
echo MSVC x64 AddressSanitizer - src/logger.cpp >> "%report%"
cl /nologo /EHsc /std:c++17 /fsanitize=address /Zi /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /Fobuild-windows-sanitizers\harness.obj /Fdbuild-windows-sanitizers\harness-compile.pdb /Febuild-windows-sanitizers\harness.exe tests\sanitizer_driver.cpp /link /INCREMENTAL:NO >> "%report%" 2>&1
if errorlevel 1 (
    more +1 < "%report%"
    goto failed
)
set "status=0"
for %%M in (memory threads undefined) do call :exercise %%M
more +1 < "%report%"
popd
exit /b %status%
:exercise
echo Running %1 under ASan >> "%report%"
build-windows-sanitizers\harness.exe %1 > "results\windows-harness-%1.log" 2>&1
set "code=%errorlevel%"
type "results\windows-harness-%1.log" >> "%report%"
echo %1 exit %code% >> "%report%"
if not "%code%"=="0" set "status=1"
exit /b 0
goto done
exit /b %errorlevel%
:clean
cmake --build "%build%" --parallel 1 --target clean
:done
set "status=%errorlevel%"
popd
exit /b %status%
:usage
echo WARNING: TSan and UBSan are not supported in MSVC in this suite for native Windows 11. Use Linux or WSL for both.
echo Harness runs AddressSanitizer only.
echo Default and all exclude known defects. Use defects to run them explicitly.
echo Usage: .\run_logger_tests.cmd [all ^| regression ^| defects ^| harness ^| clean]
exit /b 0
