 
param([ValidateSet('Debug','Release','RelWithDebInfo')][string]$Config='RelWithDebInfo',
      [ValidateSet('17','20','23','latest')][string]$Standard='17',
      [string]$GoogleTest='C:\Sandbox\googletest', [switch]$SmokeOnly)
$ErrorActionPreference='Stop'
$vswhere="${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if(Test-Path $vswhere){
    $vs=& $vswhere -latest -products '*' -version '[18.0,19.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    $bin="$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
    if(Test-Path "$bin\cmake.exe"){ $env:Path="$bin;$env:Path" }
}
$build=Join-Path $PSScriptRoot 'win64'
$opts=@('-DLOGGER_BUILD_BENCHMARKS=OFF','-DLOGGER_BUILD_SANITIZERS=OFF')
if($Standard -ne '17'){ $build+="-cpp$Standard" }
if($Standard -eq 'latest'){
    $opts+=@('-DCMAKE_CXX_STANDARD=23','-DLOGGER_MSVC_LATEST=ON')
}else{
    $opts+=@("-DCMAKE_CXX_STANDARD=$Standard",'-DLOGGER_MSVC_LATEST=OFF')
}
if($SmokeOnly){
    $build+='-smoke'
    $opts+='-DLOGGER_BUILD_UNIT_TESTS=OFF'
}elseif(Test-Path "$GoogleTest\googlemock\CMakeLists.txt"){
    $opts+=@("-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=$GoogleTest",'-DCMAKE_POLICY_VERSION_MINIMUM=3.10','-DCMAKE_POLICY_DEFAULT_CMP0148=NEW','-DCMAKE_DISABLE_FIND_PACKAGE_PythonInterp=ON','-DLOGGER_FETCH_DEPS=OFF')
}else{
    $opts+=@('-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=','-DLOGGER_FETCH_DEPS=ON')
}
& cmake -S $PSScriptRoot -B $build -G 'Visual Studio 18 2026' -A x64 @opts
if($LASTEXITCODE){exit $LASTEXITCODE}
& cmake --build $build --config $Config --parallel 1
if($LASTEXITCODE){exit $LASTEXITCODE}
& ctest --test-dir $build -C $Config --output-on-failure --no-tests=error
exit $LASTEXITCODE



