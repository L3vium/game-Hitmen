<#
.SYNOPSIS
    Builds both player builds locally (BuildGame.bat at the repo root runs this on a double-click).

.DESCRIPTION
    - Shipping -> Builds/Windows, Development (cheats) -> Builds/Windows Dev, through package_builds.ps1.
    - The version comes from Config/DefaultGame.ini (ProjectVersion) unless -Version is given.
    - Zips the Shipping build to Builds/Hitmen-<Version>-Windows.zip (without its Saved folder): the file
      publish_release.ps1 attaches to the GitHub release.
    - Keeps the symbols (Builds/_Symbols/<Version>) of the last KeepSymbols versions only.
    Builds are never committed (Builds/ is ignored): Shipping goes to a GitHub release, Development stays local.

    Needs Unreal Engine 5.7 (Epic launcher) and Visual Studio 2022 with "Game development with C++". Works with the
    editor open (-NoCompileEditor).

.EXAMPLE
    powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Packaging/build_game.ps1
    powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Packaging/build_game.ps1 -Config Shipping
    Exit codes: 0 success, 1 a build failed, 2 no version.
#>
param(
    [string] $Version = '',
    [ValidateSet('Both', 'Dev', 'Shipping')] [string] $Config = 'Both',
    [int] $KeepSymbols = 3
)

$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path

if (-not $Version) {
    $Line = Select-String -Path (Join-Path $Root 'Config\DefaultGame.ini') -Pattern '^ProjectVersion=(.+)$' | Select-Object -First 1
    if ($Line) { $Version = $Line.Matches[0].Groups[1].Value.Trim() }
}
if (-not $Version) {
    Write-Host 'No ProjectVersion in Config/DefaultGame.ini; pass -Version x.y.z.'
    exit 2
}

Write-Host "Hitmen $Version - building $Config"
& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'package_builds.ps1') -Version $Version -Config $Config
if ($LASTEXITCODE -ne 0) {
    Write-Host 'The build failed (see the RunUAT output above). Unreal Engine 5.7 and Visual Studio 2022 (C++ game development) are needed.'
    exit 1
}

$Zip = $null
if ($Config -in @('Both', 'Shipping')) {
    # The Shipping zip for the release: the build without its Saved folder (crash reports, settings stay local).
    $Ship = Join-Path $Root 'Builds\Windows'
    $Zip = Join-Path $Root "Builds\Hitmen-$Version-Windows.zip"
    Get-ChildItem (Join-Path $Root 'Builds') -Filter 'Hitmen-*-Windows.zip' | Remove-Item -Force
    $Stage = Join-Path $Root 'Builds\_ZipTmp'
    if (Test-Path $Stage) { Remove-Item -Recurse -Force $Stage }
    New-Item -ItemType Directory -Force $Stage | Out-Null
    robocopy $Ship (Join-Path $Stage 'Hitmen') /E /XD (Join-Path $Ship 'Hitmen\Saved') /XF 'Manifest_*.txt' '*.pdb' /NFL /NDL /NJH /NJS /NP | Out-Null
    Compress-Archive -Path (Join-Path $Stage 'Hitmen') -DestinationPath $Zip -CompressionLevel Optimal
    Remove-Item -Recurse -Force $Stage
}

# Symbols of the last KeepSymbols versions only.
$SymbolsRoot = Join-Path $Root 'Builds\_Symbols'
if (Test-Path $SymbolsRoot) {
    $Versions = Get-ChildItem $SymbolsRoot -Directory | Sort-Object { try { [version]$_.Name } catch { [version]'0.0' } } -Descending
    $Versions | Select-Object -Skip $KeepSymbols | ForEach-Object { Remove-Item -Recurse -Force $_.FullName }
}

Write-Host ''
Write-Host "Done: Hitmen $Version"
if ($Config -in @('Both', 'Shipping')) { Write-Host "  Shipping    -> Builds\Windows  (release zip: Builds\Hitmen-$Version-Windows.zip)" }
if ($Config -in @('Both', 'Dev')) { Write-Host '  Development -> Builds\Windows Dev  (local only, cheats on)' }
Write-Host '  Publish the Shipping build: powershell -File Tools\Packaging\publish_release.ps1'
exit 0
