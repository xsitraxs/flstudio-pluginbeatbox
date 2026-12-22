#requires -version 5.0
<#
    GrungeBox - installer for FL Studio.
    Copies GrungeBox.vst3 to the VST3 folder and prints the FL Studio setup steps.

    Usage:
        powershell -ExecutionPolicy Bypass -File install.ps1              # per-user install (no admin needed)
        powershell -ExecutionPolicy Bypass -File install.ps1 -SystemWide  # C:\Program Files\Common Files\VST3 (admin)
        powershell -ExecutionPolicy Bypass -File install.ps1 -BundlePath "D:\path\GrungeBox.vst3"
#>
param(
    [string]$BundlePath,
    [switch]$SystemWide
)

$ErrorActionPreference = "Stop"

function Find-Bundle {
    $here = $PSScriptRoot
    $repo = Split-Path -Parent $here
    $candidates = @(
        $BundlePath,
        (Join-Path $here "GrungeBox.vst3"),
        (Join-Path $repo "GrungeBox.vst3"),
        (Join-Path $repo "build\GrungeBox_artefacts\Release\VST3\GrungeBox.vst3"),
        (Join-Path $repo "GrungeBox\build\GrungeBox_artefacts\Release\VST3\GrungeBox.vst3")
    ) | Where-Object { $_ -and (Test-Path $_) }
    return $candidates | Select-Object -First 1
}

$bundle = Find-Bundle
if (-not $bundle) {
    Write-Host "[!] GrungeBox.vst3 not found." -ForegroundColor Red
    Write-Host "    Build it first:  powershell -ExecutionPolicy Bypass -File scripts\build.ps1"
    Write-Host "    Or download GrungeBox-win64.zip from GitHub Releases and unpack it next to this script."
    exit 1
}

# Per-user VST3 folder: FL Studio 20.8+ scans it without admin rights.
# System-wide: the classic C:\Program Files\Common Files\VST3 (requires admin).
$isAdmin = ([Security.Principal.WindowsPrincipal] [Security.Principal.WindowsIdentity]::GetCurrent()
          ).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)

if ($SystemWide -and -not $isAdmin) {
    Write-Host "[!] -SystemWide requires running PowerShell as Administrator." -ForegroundColor Red
    exit 1
}

if ($SystemWide) {
    $dest = Join-Path $env:ProgramFiles "Common Files\VST3"
} else {
    $dest = Join-Path $env:LOCALAPPDATA "Programs\Common Files\VST3"
}

New-Item -ItemType Directory -Force -Path $dest | Out-Null
$target = Join-Path $dest "GrungeBox.vst3"
if (Test-Path $target) { Remove-Item -Recurse -Force $target }
Copy-Item -Recurse -Force $bundle $target

Write-Host ""
Write-Host "[OK] GrungeBox installed: $target" -ForegroundColor Green
Write-Host ""
Write-Host "Next steps in FL Studio:"
Write-Host "  1. Options -> Manage Plugins -> find GrungeBox.vst3 folder and press 'Find installed plugins' (scan)"
Write-Host "  2. Add 'GrungeBox' (Synth) to any mixer track (e.g. Insert 1)"
Write-Host "  3. In the plugin window: gear icon -> VST Wrapper Settings -> Processing -> 'Auto map outputs'"
Write-Host "     Outputs land on the next mixer tracks: Kick Out / Snare Out / Hats Out / Perc & FX"
Write-Host "  4. Piano Roll: notes C5..G5 (MIDI 60..67) trigger the 8 pads, velocity + choke work"
Write-Host ""
Write-Host "Tip: double-click GrungeBox.exe (next to this script) to play with the kit outside the DAW."
