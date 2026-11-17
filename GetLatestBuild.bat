@echo off
rem Downloads the latest Shipping build from the GitHub releases into Builds\Windows. No Unreal, no login needed.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Tools\Packaging\get_latest_build.ps1" %*
pause
