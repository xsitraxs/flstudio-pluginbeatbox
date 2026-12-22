@echo off
rem GrungeBox installer - just double-click this file (no admin needed).
rem This wrapper bypasses the PowerShell execution policy that blocks plain .ps1 launches
rem and unblocks downloaded files (Mark of the Web).
powershell -NoProfile -Command "Get-ChildItem -LiteralPath '%~dp0' -Filter *.ps1 | Unblock-File"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" %*
pause
