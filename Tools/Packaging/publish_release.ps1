<#
.SYNOPSIS
    Publishes the Shipping build as the GitHub release v<Version> and removes the older releases.

.DESCRIPTION
    - Attaches Builds/Hitmen-<Version>-Windows.zip (made by build_game.ps1 / BuildGame.bat) to release v<Version>,
      tagged on the pushed branch (-Target, default main), with the version's CHANGELOG section as notes.
    - Deletes every other release and its tag: only the latest build stays online (GetLatestBuild.bat fetches it).
    Release files are not Git LFS: they do not count against the LFS storage.
    Needs the GitHub CLI (winget install GitHub.cli) logged in once: gh auth login. Does not need Unreal.

.EXAMPLE
    powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Packaging/publish_release.ps1
    Exit codes: 0 published, 1 gh failed, 2 missing zip / version / gh.
#>
param(
    [string] $Version = '',
    [string] $Target = 'main'
)

$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path

if (-not $Version) {
    $Line = Select-String -Path (Join-Path $Root 'Config\DefaultGame.ini') -Pattern '^ProjectVersion=(.+)$' | Select-Object -First 1
    if ($Line) { $Version = $Line.Matches[0].Groups[1].Value.Trim() }
}
$Zip = Join-Path $Root "Builds\Hitmen-$Version-Windows.zip"
if (-not $Version -or -not (Test-Path $Zip)) {
    Write-Host "No release zip for '$Version' ($Zip): run BuildGame.bat first."
    exit 2
}
if (-not (Get-Command gh -ErrorAction SilentlyContinue)) {
    Write-Host 'GitHub CLI missing: winget install GitHub.cli, then gh auth login.'
    exit 2
}

# owner/repo from the origin remote (https or ssh).
$Remote = (git -C $Root remote get-url origin).Trim()
if ($Remote -notmatch 'github\.com[:/](.+?)(\.git)?$') {
    Write-Host "origin is not a GitHub repository: $Remote"
    exit 2
}
$Repo = $Matches[1]
$Tag = "v$Version"

# Notes: this version's CHANGELOG section.
$Notes = Join-Path $env:TEMP "hitmen-release-$Version.md"
$Changelog = Get-Content (Join-Path $Root 'docs\CHANGELOG.md')
$Start = ($Changelog | Select-String -Pattern ("^## \[?" + [regex]::Escape($Version)) | Select-Object -First 1).LineNumber
if ($Start) {
    $Section = @()
    for ($I = $Start; $I -lt $Changelog.Count -and $Changelog[$I] -notmatch '^## '; $I++) { $Section += $Changelog[$I] }
    Set-Content -Path $Notes -Value ($Section -join "`n") -Encoding utf8
} else {
    Set-Content -Path $Notes -Value "Hitmen $Version" -Encoding utf8
}

Write-Host "Publishing $Tag on $Repo ($([math]::Round((Get-Item $Zip).Length / 1MB)) MB)..."
gh release view $Tag --repo $Repo *> $null
if ($LASTEXITCODE -eq 0) {
    gh release upload $Tag $Zip --repo $Repo --clobber
} else {
    gh release create $Tag $Zip --repo $Repo --target $Target --title "Hitmen $Version" --notes-file $Notes --latest
}
if ($LASTEXITCODE -ne 0) {
    Write-Host 'gh failed (logged in? gh auth status).'
    exit 1
}

# Only the latest build stays online.
$Others = gh release list --repo $Repo --limit 100 --json tagName --jq '.[].tagName' | Where-Object { $_ -and $_ -ne $Tag }
foreach ($Old in $Others) {
    Write-Host "Removing the older release $Old"
    gh release delete $Old --repo $Repo --cleanup-tag --yes
}
Write-Host "Done: https://github.com/$Repo/releases/tag/$Tag"
exit 0
