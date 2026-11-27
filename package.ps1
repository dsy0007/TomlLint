# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 dsy0007
#
# package.ps1 - create release zips + SHA-256 + nppPluginList entries
#
# Usage:
#   .\package.ps1                      # package existing build\x64 output
#   .\package.ps1 -Arch x64,Win32,ARM64 -Build
#
# Output (dist\):
#   TomlLint-<ver>-x64.zip / -x86.zip / -arm64.zip   (TomlLint.dll at zip root)
#   pl.x64.entry.json / pl.x86.entry.json / pl.arm64.entry.json
#   SHA256SUMS.txt

param(
    [string[]]$Arch = @('x64'),
    [switch]$Build
)
$ErrorActionPreference = 'Stop'

# allow "x64,Win32" as one argument (powershell -File passes plain strings)
$Arch = @($Arch | ForEach-Object { $_ -split '[,\s]+' } | Where-Object { $_ })

$Root     = $PSScriptRoot
$Repo     = 'https://github.com/dsy0007/TomlLint'
$NppMin   = '[8.7,]'   # TOML language type and APIs used by the plugin exist since Notepad++ 8.7
$Desc     = 'Offline TOML syntax checker and formatter. Real-time linting with inline errors and fix hints, TOML 1.0 strict mode, = alignment formatter, settings stored in TOML. English/Korean UI.'
$Author   = 'dsy0007'

# ---- version (src\version.h) ----------------------------------------------
$verH = Get-Content (Join-Path $Root 'src\version.h') -Raw
$m = [regex]::Match($verH, 'TOMLLINT_VERSION_STR\s+"([0-9.]+)"')
if (-not $m.Success) { throw 'TOMLLINT_VERSION_STR not found in src\version.h' }
$Ver = $m.Groups[1].Value

$Dist = Join-Path $Root 'dist'
New-Item -ItemType Directory -Force $Dist | Out-Null

$listName = @{ 'x64' = 'x64'; 'Win32' = 'x86'; 'ARM64' = 'arm64' }

foreach ($a in $Arch) {
    if (-not $listName.ContainsKey($a)) { throw "unknown arch '$a' (x64, Win32, ARM64)" }
    $tag = $listName[$a]

    if ($Build) {
        $env:NOPAUSE = '1'
        & cmd /c "`"$Root\build.bat`" $a"
        if ($LASTEXITCODE -ne 0) { throw "build failed: $a" }
    }

    $dll = Join-Path $Root "build\$a\Release\TomlLint.dll"
    if (-not (Test-Path $dll)) { throw "not found: $dll  (run build.bat $a first)" }

    # nppPluginList validator requires DLL version == list version
    $fv = (Get-Item $dll).VersionInfo.FileVersion
    if ($fv -ne "$Ver.0") { throw "DLL version '$fv' does not match '$Ver.0' - rebuild $a" }

    $zipName = "TomlLint-$Ver-$tag.zip"
    $zip = Join-Path $Dist $zipName
    if (Test-Path $zip) { Remove-Item $zip }
    Compress-Archive -Path $dll -DestinationPath $zip   # TomlLint.dll at zip root

    $hash = (Get-FileHash $zip -Algorithm SHA256).Hash.ToLower()

    # entry for src\pl.<tag>.json (tab-indented like the list itself)
    $entry = @"
		{
			"folder-name": "TomlLint",
			"display-name": "TOML Lint",
			"version": "$Ver",
			"npp-compatible-versions": "$NppMin",
			"id": "$hash",
			"repository": "$Repo/releases/download/v$Ver/$zipName",
			"description": "$Desc",
			"author": "$Author",
			"homepage": "$Repo"
		}
"@
    [IO.File]::WriteAllText((Join-Path $Dist "pl.$tag.entry.json"), $entry + "`n")

    Write-Host ''
    Write-Host "[OK] $zipName"
    Write-Host "     SHA-256: $hash"
}

# SHA256SUMS.txt: all zips currently in dist\ (current version only)
$all = Get-ChildItem $Dist -Filter "TomlLint-$Ver-*.zip" | Sort-Object Name | ForEach-Object {
    "$((Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower())  $($_.Name)"
}
[IO.File]::WriteAllText((Join-Path $Dist 'SHA256SUMS.txt'), (($all -join "`n") + "`n"))
Write-Host ''
Write-Host "Output: $Dist"
