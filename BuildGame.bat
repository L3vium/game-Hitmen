@echo off
rem Builds both player builds: Shipping -> Builds\Windows (+ the release zip), Development -> Builds\Windows Dev.
rem Needs Unreal Engine 5.7 (Epic launcher) and Visual Studio 2022 with "Game development with C++".
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Tools\Packaging\build_game.ps1" %*
pause
