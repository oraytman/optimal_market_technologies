param(
    [ValidateSet('all','98','03','11','14','17','20','23','latest')]
    [string]$Standard='all',
    [string]$GoogleTest='C:\Sandbox\googletest',
    [switch]$Build
)
$ErrorActionPreference='Stop'
$finder="${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs=& $finder -latest -products '*' -version '[18.0,19.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install Visual Studio 2026 with the x64 C++ tools.' }
$cmake="$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if (!(Test-Path $cmake)) { $cmake=(Get-Command cmake.exe).Source }
$modes=if ($Standard -eq 'all') { '98','03','11','14','17','20','23','latest' } else { $Standard }
foreach ($mode in $modes) {
    $out=Join-Path $PSScriptRoot "solutions\cpp$mode"
    $src=$PSScriptRoot
    $flags=@()
    $target='logger_tests'
    if ($mode -in '98','03','11','14') {
        $src=Join-Path $PSScriptRoot 'cmake\legacy'
        $flags+="-DLEGACY_STANDARD=$mode"
        $target='logger_demo'
    } else {
        $std=if ($mode -eq 'latest') { '23' } else { $mode }
        $flags+=@("-DCMAKE_CXX_STANDARD=$std","-DLOGGER_MSVC_LATEST=$($mode -eq 'latest')",'-DLOGGER_BUILD_SANITIZERS=OFF')
        if (Test-Path "$GoogleTest\googlemock\CMakeLists.txt") {
            $flags+=@("-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=$GoogleTest",'-DCMAKE_POLICY_VERSION_MINIMUM=3.10','-DCMAKE_DISABLE_FIND_PACKAGE_PythonInterp=ON')
        }
    }
    & $cmake -S $src -B $out -G 'Visual Studio 18 2026' -A x64 @flags
    if ($LASTEXITCODE -or !(Test-Path "$out\LoggerTestSuite.slnx")) { throw "Generation failed for C++$mode. Check CMake 4.3+." }
    Write-Host "$out\LoggerTestSuite.slnx"
    if ($Build) {
        & $cmake --build $out --config Release --target $target
        if ($LASTEXITCODE) { throw "Build failed for C++$mode" }
    }
}
