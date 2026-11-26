# Installs a Voice Match build that already exists on disk.
# Does not compile, download, or invent a DLL. If no DLL is found, it exits
# with an error and tells you where the Windows CI artifact comes from.
#Requires -Version 5.1
[CmdletBinding()]
param(
    [string]$ObsRoot = "",
    [string]$Configuration = "RelWithDebInfo",
    [switch]$DryRun
)

$ErrorActionPreference = "Stop"
$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
$Root = (Resolve-Path (Join-Path $Here "..")).Path
$Plugin = Join-Path $Root "plugin"
$Name = "voice-match-h1n"

function Find-BuiltDll {
    $candidates = @(
        (Join-Path $Plugin "build_x64\rundir\$Configuration\$Name.dll"),
        (Join-Path $Plugin "release\$Configuration\$Name\bin\64bit\$Name.dll"),
        (Join-Path $Plugin "release\$Configuration\$Name.dll")
    )
    foreach ($path in $candidates) {
        if (Test-Path -LiteralPath $path) { return (Resolve-Path -LiteralPath $path).Path }
    }
    if (Test-Path -LiteralPath $Plugin) {
        $hit = Get-ChildItem -Path $Plugin -Recurse -Filter "$Name.dll" -ErrorAction SilentlyContinue |
            Where-Object { $_.FullName -notmatch '\\CMakeFiles\\|\\obj\\' } |
            Select-Object -First 1
        if ($hit) { return $hit.FullName }
    }
    return $null
}

function Find-ObsRoot {
    param([string]$Hint)
    if ($Hint -ne "") {
        if (-not (Test-Path -LiteralPath (Join-Path $Hint "obs-plugins\64bit"))) {
            throw "ObsRoot does not look like an OBS install (missing obs-plugins\64bit): $Hint"
        }
        return (Resolve-Path -LiteralPath $Hint).Path
    }
    $guesses = @(
        (Join-Path $env:ProgramFiles "obs-studio"),
        (Join-Path ${env:ProgramFiles(x86)} "obs-studio")
    )
    foreach ($guess in $guesses) {
        if ($guess -and (Test-Path -LiteralPath (Join-Path $guess "obs-plugins\64bit"))) {
            return (Resolve-Path -LiteralPath $guess).Path
        }
    }
    throw "OBS was not found under Program Files. Re-run with -ObsRoot 'D:\OBS'."
}

$dll = Find-BuiltDll
if (-not $dll) {
    Write-Error @"
No $Name.dll on this machine.
This installer does not build OBS and it will not write a placeholder DLL.
Build on Windows with CI=1:
  pwsh obs_plugins/plugin/.github/scripts/Build-Windows.ps1
or download the voice-match-windows artifact from the obs-plugins GitHub Action
on branch obs, unpack it, and place voice-match-h1n.dll where this script looks
(plugin/build_x64/rundir/$Configuration/ or plugin/release/$Configuration/).
"@
    exit 2
}

$obs = Find-ObsRoot -Hint $ObsRoot
$dllDestDir = Join-Path $obs "obs-plugins\64bit"
$dataDest = Join-Path $obs "data\obs-plugins\$Name"
$localeSrc = Join-Path $Plugin "data"

Write-Host "DLL:    $dll"
Write-Host "OBS:    $obs"
Write-Host "Locale: $localeSrc -> $dataDest"
Write-Host "Scripts stay where they are. In OBS: Tools > Scripts > +"
Write-Host "  $(Join-Path $Root 'scripts\isolate_voice.lua')"
Write-Host "  $(Join-Path $Root 'scripts\voice_match.lua')"
Write-Host "  $(Join-Path $Root 'scripts\voice_match.py')  (APPROXIMATE stock chain only)"
Write-Host "CLI, if you built it: voice-match.exe profile|plan|render|verify"
Write-Host "Both filters on one source share a single sync offset. The second filter will not overwrite a non-zero offset. Eye-bypass skips the audio callback, so it also skips the offset update."

if ($DryRun) {
    Write-Host "Dry run. Nothing copied."
    exit 0
}

New-Item -ItemType Directory -Force -Path $dllDestDir | Out-Null
New-Item -ItemType Directory -Force -Path $dataDest | Out-Null
Copy-Item -LiteralPath $dll -Destination (Join-Path $dllDestDir "$Name.dll") -Force
Copy-Item -Path (Join-Path $localeSrc "*") -Destination $dataDest -Recurse -Force
Write-Host "Installed $Name.dll and locale data. Restart OBS."
