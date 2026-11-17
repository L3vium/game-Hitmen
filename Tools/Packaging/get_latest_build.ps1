<#
.SYNOPSIS
    Downloads the latest Shipping build from the GitHub releases into Builds/Windows (GetLatestBuild.bat at the
    repo root runs this on a double-click).

.DESCRIPTION
    The repository is public: no login, no GitHub CLI, no Unreal needed. The build's Saved folder (crash reports,
    settings) is kept when the build is replaced.

.EXAMPLE
    powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Packaging/get_latest_build.ps1
    Exit codes: 0 done, 1 download failed, 2 no release.
#>
param([string] $Repo = '')

$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

if (-not $Repo) {
    $Remote = ''
    try { $Remote = (git -C $Root remote get-url origin).Trim() } catch { }
    if ($Remote -match 'github\.com[:/](.+?)(\.git)?$') { $Repo = $Matches[1] } else { $Repo = 'L3vium/game-goobyrFPS' }
}

try {
    $Release = Invoke-RestMethod -Uri "https://api.github.com/repos/$Repo/releases/latest" -Headers @{ 'User-Agent' = 'Hitmen-GetLatestBuild' }
} catch {
    Write-Host "No release found on $Repo ($($_.Exception.Message))."
    exit 2
}
$Asset = $Release.assets | Where-Object { $_.name -like 'Hitmen-*-Windows.zip' } | Select-Object -First 1
if (-not $Asset) {
    Write-Host "Release $($Release.tag_name) has no Hitmen-*-Windows.zip."
    exit 2
}

$Builds = Join-Path $Root 'Builds'
New-Item -ItemType Directory -Force $Builds | Out-Null
$Zip = Join-Path $Builds $Asset.name
Write-Host "Downloading $($Release.tag_name): $($Asset.name) ($([math]::Round($Asset.size / 1MB)) MB)..."
try {
    Invoke-WebRequest -Uri $Asset.browser_download_url -OutFile $Zip -UseBasicParsing -Headers @{ 'User-Agent' = 'Hitmen-GetLatestBuild' }
} catch {
    Write-Host "Download failed: $($_.Exception.Message)"
    exit 1
}

$Temp = Join-Path $Builds '_GetTmp'
if (Test-Path $Temp) { Remove-Item -Recurse -Force $Temp }
Expand-Archive -Path $Zip -DestinationPath $Temp
$Dest = Join-Path $Builds 'Windows'
$SavedKeep = $null
$DestSaved = Join-Path $Dest 'Hitmen\Saved'
if (Test-Path $DestSaved) {
    $SavedKeep = Join-Path $Builds '_GetTmp_Saved'
    if (Test-Path $SavedKeep) { Remove-Item -Recurse -Force $SavedKeep }
    Move-Item $DestSaved $SavedKeep
}
if (Test-Path $Dest) { Remove-Item -Recurse -Force $Dest }
Move-Item (Join-Path $Temp 'Hitmen') $Dest
if ($SavedKeep) { Move-Item $SavedKeep (Join-Path $Dest 'Hitmen\Saved') }
Remove-Item -Recurse -Force $Temp
Remove-Item -Force $Zip
Write-Host "Done: $($Release.tag_name) in Builds\Windows (run Hitmen.exe)."
exit 0
