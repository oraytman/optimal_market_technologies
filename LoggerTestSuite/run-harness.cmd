@echo off
setlocal EnableExtensions
pushd "%~dp0" || exit /b 1
if not exist results mkdir results
set "report=results\windows-harness.log"
echo WARNING: TSan and UBSan are not implemented in this suite for native Windows 11. Use Linux or WSL for both. > "%report%"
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
:failed
popd
exit /b 1
