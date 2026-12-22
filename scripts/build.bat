@echo off
rem GrungeBox build from source - requires Visual Studio 2022 + CMake.
rem Double-click to build VST3 + Standalone and install into FL Studio.
powershell -NoProfile -Command "Get-ChildItem -LiteralPath '%~dp0' -Filter *.ps1 | Unblock-File"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" %*
pause
