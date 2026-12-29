@echo off
rem Copyright 2026 UnrealEssence. All Rights Reserved.
rem PackageForFab - single-file launcher: the PowerShell code is embedded below.
setlocal
set "PFF_DIR=%~dp0"
set "PFF_FILE=%~f0"
powershell -NoProfile -ExecutionPolicy Bypass -Command "$s=[IO.File]::ReadAllText($env:PFF_FILE); $i=$s.IndexOf('#PS'+'-BEGIN'); Invoke-Expression $s.Substring($i)"
echo.
pause
exit /b
#PS-BEGIN
# Copyright 2026 UnrealEssence. All Rights Reserved.
<#
.SYNOPSIS
  Packs the plugin into ready-to-upload ZIP files for Fab, one per engine version.
.DESCRIPTION
  Place this file and PackageForFab.bat in the plugin root (next to the .uplugin).
  The source .uplugin is never modified. For each requested engine version the script:
    1. builds a clean staging copy (only allow-listed folders/files, no Binaries/Intermediate/Saved);
    1b. adds the copyright line to .h/.cpp files that do not have one (staged copy only);
    2. generates Config/FilterPlugin.ini (creating Config if needed) listing every file/folder
       outside the standard structure (e.g. README, Docs); an existing one in the staged copy is replaced;
    3. patches the staged .uplugin (EngineVersion, Version, VersionName, Win64 everywhere);
    4. writes <EngineVersion>_<PluginName>_<SemVer>.zip next to the plugin folder.
#>

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem

# ---- Settings you may want to change ------------------------------------------------------
$IncludeFolders = @('Config', 'Content', 'Resources', 'Source', 'Docs', 'Shaders')
$IncludeFilePatterns = @('*.uplugin', 'README*', 'LICENSE*', 'NOTICE*')
$ExcludeDirNames = @('Binaries', 'Intermediate', 'Saved', '.git', '.vs', '.idea')
$StandardEntries = @('Config', 'Content', 'Resources', 'Source', 'Shaders', 'Binaries', 'Intermediate')
$CopyrightLine = '// Copyright 2026 UnrealEssence. All Rights Reserved.'
$CopyrightExtensions = @('.h', '.cpp')   # files that must carry the line
$CopyrightScanLines = 10                  # a file with "copyright" in its first N lines is left as is
$Platform = 'Win64'
$ZipRootFolderName = $true   # put files inside a <PluginName>/ folder in the ZIP
# -------------------------------------------------------------------------------------------

$PluginDir = $env:PFF_DIR.TrimEnd('\')
$UPlugin = Get-ChildItem -Path $PluginDir -Filter *.uplugin -File | Select-Object -First 1
if (-not $UPlugin) { throw "No .uplugin found in $PluginDir" }
$PluginName = [IO.Path]::GetFileNameWithoutExtension($UPlugin.Name)
$OutDir = Split-Path -Parent $PluginDir

$src = Get-Content -Raw -Encoding UTF8 $UPlugin.FullName | ConvertFrom-Json
$defaultSemVer = if ($src.VersionName) { [string]$src.VersionName } else { '1.0.0' }

Write-Host ""
Write-Host "Plugin: $PluginName"
$engineInput = Read-Host "Engine versions, comma separated (e.g. 5.6,5.7,5.8)"
$versions = @($engineInput -split '[,; ]+' | Where-Object { $_ -ne '' })
if ($versions.Count -eq 0) { throw "No engine versions given." }
foreach ($v in $versions) {
    if ($v -notmatch '^\d+\.\d+$') { throw "Bad engine version '$v'. Use the form 5.7" }
}

$semInput = Read-Host "Plugin version, SemVer [$defaultSemVer]"
$semVer = if ([string]::IsNullOrWhiteSpace($semInput)) { $defaultSemVer } else { $semInput.Trim() }
if ($semVer -notmatch '^(\d+)\.(\d+)\.(\d+)(-[0-9A-Za-z\.-]+)?(\+[0-9A-Za-z\.-]+)?$') {
    throw "'$semVer' is not valid SemVer (expected MAJOR.MINOR.PATCH)"
}
# Fab/UE "Version" must be an integer: MAJOR*10000 + MINOR*100 + PATCH
$versionInt = [int]$Matches[1] * 10000 + [int]$Matches[2] * 100 + [int]$Matches[3]

function Set-Prop($obj, [string]$name, $value) {
    if ($obj.PSObject.Properties[$name]) { $obj.$name = $value }
    else { $obj | Add-Member -NotePropertyName $name -NotePropertyValue $value }
}

function Copy-Filtered([string]$from, [string]$to) {
    New-Item -ItemType Directory -Force -Path $to | Out-Null
    foreach ($item in Get-ChildItem -LiteralPath $from -Force) {
        if ($item.PSIsContainer) {
            if ($ExcludeDirNames -contains $item.Name) { continue }
            Copy-Filtered $item.FullName (Join-Path $to $item.Name)
        } else {
            Copy-Item -LiteralPath $item.FullName -Destination (Join-Path $to $item.Name)
        }
    }
}

function New-ZipForwardSlashes([string]$dir, [string]$zipPath, [string]$prefix) {
    if (Test-Path $zipPath) { Remove-Item $zipPath -Force }
    $zip = [IO.Compression.ZipFile]::Open($zipPath, 'Create')
    try {
        $base = (Resolve-Path $dir).Path.TrimEnd('\')
        foreach ($f in Get-ChildItem -LiteralPath $dir -Recurse -File -Force) {
            $rel = $f.FullName.Substring($base.Length + 1).Replace('\', '/')
            if ($prefix) { $rel = "$prefix/$rel" }
            [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $f.FullName, $rel, 'Optimal')
        }
    } finally { $zip.Dispose() }
}

$utf8NoBom = New-Object System.Text.UTF8Encoding($false)

foreach ($engine in $versions) {
    $stage = Join-Path ([IO.Path]::GetTempPath()) ("FabPack_{0}_{1}" -f $PluginName, [Guid]::NewGuid().ToString('N'))
    try {
        New-Item -ItemType Directory -Force -Path $stage | Out-Null

        foreach ($name in $IncludeFolders) {
            $p = Join-Path $PluginDir $name
            if (Test-Path -LiteralPath $p -PathType Container) { Copy-Filtered $p (Join-Path $stage $name) }
        }
        foreach ($pattern in $IncludeFilePatterns) {
            Get-ChildItem -LiteralPath $PluginDir -Filter $pattern -File | ForEach-Object {
                Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $stage $_.Name)
            }
        }

        # Add the copyright line to source files that lack one (staged copy only)
        $added = 0
        foreach ($file in Get-ChildItem -LiteralPath $stage -Recurse -File -Force) {
            if ($CopyrightExtensions -notcontains $file.Extension.ToLowerInvariant()) { continue }
            $bytes = [IO.File]::ReadAllBytes($file.FullName)
            $hasBom = ($bytes.Length -ge 3 -and $bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB -and $bytes[2] -eq 0xBF)
            $text = [IO.File]::ReadAllText($file.FullName)
            $head = ($text -split "\r?\n" | Select-Object -First $CopyrightScanLines) -join "`n"
            if ($head -match '(?i)copyright') { continue }
            $nl = if ($text.Contains("`r`n")) { "`r`n" } else { "`n" }
            $newText = $CopyrightLine + $nl + $nl + $text
            [IO.File]::WriteAllText($file.FullName, $newText, (New-Object System.Text.UTF8Encoding($hasBom)))
            $added++
        }
        if ($added -gt 0) { Write-Host "    Copyright line added to $added file(s)" }

        # Generate Config/FilterPlugin.ini listing everything outside the standard plugin structure
        $nonStandard = @()
        foreach ($item in Get-ChildItem -LiteralPath $stage -Force) {
            if ($StandardEntries -contains $item.Name) { continue }
            if (-not $item.PSIsContainer -and $item.Extension -ieq '.uplugin') { continue }
            if ($item.PSIsContainer) { $nonStandard += "/$($item.Name)/..." }
            else { $nonStandard += "/$($item.Name)" }
        }
        if ($nonStandard.Count -gt 0) {
            $configDir = Join-Path $stage 'Config'
            if (-not (Test-Path -LiteralPath $configDir)) { New-Item -ItemType Directory -Force -Path $configDir | Out-Null }
            $filterText = "[FilterPlugin]`r`n" + ($nonStandard -join "`r`n") + "`r`n"
            [IO.File]::WriteAllText((Join-Path $configDir 'FilterPlugin.ini'), $filterText, $utf8NoBom)
            Write-Host ("    FilterPlugin.ini: " + ($nonStandard -join ', '))
        }

        # Patch the staged .uplugin only
        $stagedPlugin = Join-Path $stage $UPlugin.Name
        $j = Get-Content -Raw -Encoding UTF8 $stagedPlugin | ConvertFrom-Json
        Set-Prop $j 'EngineVersion' "$engine.0"
        Set-Prop $j 'Version' $versionInt
        Set-Prop $j 'VersionName' $semVer
        Set-Prop $j 'SupportedTargetPlatforms' @($Platform)
        if ($j.Modules) {
            foreach ($m in $j.Modules) { Set-Prop $m 'PlatformAllowList' @($Platform) }
        }
        [IO.File]::WriteAllText($stagedPlugin, ($j | ConvertTo-Json -Depth 20), $utf8NoBom)

        $zipName = "{0}_{1}_{2}.zip" -f $engine, $PluginName, $semVer
        $zipPath = Join-Path $OutDir $zipName
        $prefix = if ($ZipRootFolderName) { $PluginName } else { '' }
        New-ZipForwardSlashes $stage $zipPath $prefix
        Write-Host "OK  $zipPath"
    } finally {
        if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
    }
}

Write-Host ""
Write-Host "Done."
