pwsh.exe -ExecutionPolicy AllSigned

param([string]$Destination='C:\Sandbox\optimal_market_technologies\LoggerTestSuite',[switch]$CopyOnly)
$ErrorActionPreference='Stop'
$source=Join-Path $PSScriptRoot 'LoggerWin'
$dest=(Resolve-Path -LiteralPath $Destination).Path
$backup=$dest+'.backup-'+(Get-Date -Format 'yyyyMMdd-HHmmss-fff')
$files=@('CMakeLists.txt','Build-Windows.ps1','run_all_tests','src\logger.cpp','tests\legacy_logger.hpp','tests\logger_test.cpp','tests\sanitizer_driver.cpp','tools\smoke.cpp','Windows-results.log','cpp17.log','cpp20.log','cpp23.log','cpplatest.log')
foreach($file in $files){
    if(!(Test-Path -LiteralPath (Join-Path $source $file) -PathType Leaf)){throw "Missing source $file"}
}
New-Item -ItemType Directory -Path $backup | Out-Null
Write-Host "Backup of replaced files: $backup"
foreach($file in $files){
    $target=Join-Path $dest $file
    if(Test-Path -LiteralPath $target){
        $saved=Join-Path $backup $file
        [IO.Directory]::CreateDirectory((Split-Path $saved)) | Out-Null
        Copy-Item -LiteralPath $target -Destination $saved
        if((Get-FileHash $target).Hash -ne (Get-FileHash $saved).Hash){throw "Backup mismatch $file"}
    }
}
foreach($file in $files){
    $target=Join-Path $dest $file
    $from=Join-Path $source $file
    [IO.Directory]::CreateDirectory((Split-Path $target)) | Out-Null
    Copy-Item -LiteralPath $from -Destination $target
    if((Get-FileHash $target).Hash -ne (Get-FileHash $from).Hash){throw "Copy mismatch $file"}
}
Write-Host "Verified all $($files.Count) files in $dest"
if($CopyOnly){return}
$builder=Join-Path $dest 'Build-Windows.ps1'
foreach($mode in '17','20','23','latest','smoke'){
    if($mode -eq 'smoke'){ & $builder -SmokeOnly }else{ & $builder -Standard $mode }
    if($LASTEXITCODE -ne 0){throw "Build or tests failed for $mode"}
}
