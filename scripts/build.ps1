#requires -version 5.0
<#
    GrungeBox - build from source (Windows, Visual Studio 2022 + CMake).

    Usage:
        powershell -ExecutionPolicy Bypass -File scripts\build.ps1
        powershell -ExecutionPolicy Bypass -File scripts\build.ps1 -SkipInstall
#>
param(
    [string]$Config = "Release",
    [switch]$SkipInstall
)

$ErrorActionPreference = "Stop"

$repo = Split-Path -Parent $PSScriptRoot
$src = Join-Path $repo "GrungeBox"
$build = Join-Path $repo "build"

if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    Write-Host "[!] CMake not found." -ForegroundColor Red
    Write-Host "    Install Visual Studio 2022 with the 'Desktop development with C++' workload"
    Write-Host "    (it includes CMake), or install CMake separately: https://cmake.org/download/"
    exit 1
}

Write-Host "[1/3] Configure..." -ForegroundColor Cyan
cmake -S $src -B $build -G "Visual Studio 17 2022" -A x64
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "[2/3] Build VST3 + Standalone ($Config)..." -ForegroundColor Cyan
cmake --build $build --config $Config --target GrungeBox_VST3 GrungeBox_Standalone --parallel
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$vst3 = Join-Path $build "GrungeBox_artefacts\$Config\VST3\GrungeBox.vst3"
Write-Host ""
Write-Host "[OK] Build finished: $vst3" -ForegroundColor Green

if (-not $SkipInstall) {
    Write-Host "[3/3] Install into FL Studio..." -ForegroundColor Cyan
    & (Join-Path $PSScriptRoot "install.ps1") -BundlePath $vst3
} else {
    Write-Host "[3/3] Install skipped (-SkipInstall)."
}
